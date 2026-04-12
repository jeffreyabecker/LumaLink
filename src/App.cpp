#include "App.h"

#include "LumaLinkBuild.h"

#include "config/DeviceConfig.h"
#include <cassert>
#include <module/ModuleRegistry.h>
#include "render/RenderTiming.h"

namespace lumalink
{

namespace
{

#ifndef LUMALINK_RENDER_TASK_STACK_SIZE
#define LUMALINK_RENDER_TASK_STACK_SIZE (4096)
#endif
static constexpr uint32_t RenderTaskStackSize = LUMALINK_RENDER_TASK_STACK_SIZE;

#ifndef LUMALINK_RENDER_TASK_PRIORITY
#define LUMALINK_RENDER_TASK_PRIORITY (5)
#endif
static constexpr uint32_t RenderTaskPriority = LUMALINK_RENDER_TASK_PRIORITY;

static constexpr std::string_view RenderTaskName = "render.loop";
static constexpr std::string_view RenderTaskOwner = "App";

void registerDefaultHardwarePools(HardwareManager& hardwareManager)
{
    (void)hardwareManager.registerPool(HardwareResourcePool{"gpioPin", GpioPinCount, 0, GpioPinCount, true});
    (void)hardwareManager.registerPool(HardwareResourcePool{"pioUnit", PioUnitCount, 0, PioUnitCount, true});
    (void)hardwareManager.registerPool(
        HardwareResourcePool{"pioStateMachine", PioStateMachineCount, 0, PioStateMachineCount, true});
    (void)hardwareManager.registerPool(HardwareResourcePool{"dmaChannel", DmaChannelCount, 0, DmaChannelCount, true});
    (void)hardwareManager.registerPool(HardwareResourcePool{"spiBus", SpiBusCount, 0, SpiBusCount, true});
    (void)hardwareManager.registerPool(HardwareResourcePool{"i2cBus", I2cBusCount, 0, I2cBusCount, true});
    (void)hardwareManager.registerPool(HardwareResourcePool{"uart", UartCount, 0, UartCount, true});
    (void)hardwareManager.registerPool(HardwareResourcePool{"pwmSlice", PwmSliceCount, 0, PwmSliceCount, true});
}

lumalink::platform::filesystem::IFileSystem& requireFilesystem(ServiceRegistry& services)
{
    auto* filesystem = services.find<lumalink::platform::filesystem::IFileSystem>(ServiceRegistry::FileSystemServiceTag);
    assert(filesystem != nullptr);
    return *filesystem;
}

IRuntimeServices* findRuntimeServices(ServiceRegistry& services)
{
    return services.find<IRuntimeServices>(ServiceRegistry::RuntimeServicesServiceTag);
}

uint16_t readHttpListenPort(ServiceRegistry& services)
{
    if (auto* listenPort = services.find<uint16_t>(ServiceRegistry::HttpListenPortServiceTag))
    {
        return *listenPort;
    }

    return 80;
}

} // namespace

App::App(const AppDependencies& dependencies)
    : logger_(&dependencies.logger), services_(&dependencies.services), filesystem_(&requireFilesystem(dependencies.services)),
      runtimeServices_(findRuntimeServices(dependencies.services)),
      runtimeControl_(runtimeServices_ != nullptr ? runtimeServices_->runtimeControl() : nullptr),
      httpListenPort_(readHttpListenPort(dependencies.services)),
      configurationManager_(*filesystem_, dependencies.configPath), hardwareManager_(),
      sceneManager_(configurationManager_), presetValueStore_(configurationManager_),
      renderingManager_(configurationManager_),
      sceneApplicationService_(sceneManager_, effectRegistrationProvider_, renderingManager_, runtimeControl_),
      systemControlService_(renderingManager_, hardwareManager_, runtimeControl_),
      renderCommandQueue_(runtimeServices_ != nullptr ? runtimeServices_->createRenderCommandQueue() : nullptr),
      outputFactory_(logger_),
      tasks_(runtimeServices_ != nullptr ? runtimeServices_->taskRuntime() : nullptr),
      moduleManager_()
{
    renderingManager_.bindEffectManager(effectRegistrationProvider_);
    renderingManager_.bindOutputFactory(outputFactory_);

    if (renderCommandQueue_ != nullptr)
    {
        renderingManager_.bindRenderCommandQueue(*renderCommandQueue_);
    }
}

bool App::add(ModuleRegistration registration)
{
    return moduleManager_.add(std::move(registration));
}

ModuleManager::ModuleRange App::modules() const
{
    return moduleManager_.modules();
}

Module* App::findModule(const std::string_view name) const
{
    return moduleManager_.findModule(name);
}

void App::setUp()
{
    (void)initializeModules(moduleManager_);

    (void)ensureRenderTaskRegistered();
    (void)registerKernelOutputTypes();
    renderPipeline_.reset();

    refreshServices(*services_);
    (void)moduleManager_.initialize(*services_);

    (void)configurationManager_.begin();
    registerDefaultHardwarePools(hardwareManager_);
    (void)hardwareManager_.begin();
    (void)sceneManager_.begin();
    (void)presetValueStore_.begin();
    (void)renderingManager_.begin();

    refreshServices(*services_);
    (void)moduleManager_.configure(*services_);

    started_ = false;
    modulesStarted_ = false;
    modulesShutdown_ = false;

    const DeviceConfig& deviceConfig = StaticDeviceConfig;

    if (logger_ != nullptr)
    {
        logger_->info(std::string("Device name: ") + deviceConfig.name, std::string("config:device"));
    }
}

bool App::start()
{
    if (started_)
    {
        return true;
    }

    if (renderCommandQueue_ == nullptr)
    {
        return false;
    }

    const auto* effectRegistrations =
        services_->find<IFindEffectRegistrations>(ServiceRegistry::IFindEffectRegistrationsServiceTag);
    const auto* paletteCreator = services_->find<ICreatePalettes>(ServiceRegistry::ICreatePalettesServiceTag);

    renderPipeline_.emplace(*renderCommandQueue_, outputFactory_, effectRegistrations, paletteCreator, logger_);
    refreshServices(*services_);

    if (!moduleManager_.start(*services_))
    {
        renderPipeline_.reset();
        refreshServices(*services_);
        modulesStarted_ = true;
        modulesShutdown_ = false;
        shutdownModules();
        return false;
    }

    if (!tasks_.startAll())
    {
        renderPipeline_.reset();
        refreshServices(*services_);
        tasks_.requestStop();
        tasks_.join();
        modulesStarted_ = true;
        modulesShutdown_ = false;
        shutdownModules();
        return false;
    }

    started_ = true;
    modulesStarted_ = true;
    modulesShutdown_ = false;
    return true;
}

void App::requestStop()
{
    tasks_.requestStop();
}

void App::join()
{
    tasks_.join();
    shutdownModules();
}

void App::runRenderIteration()
{
    if (renderPipeline_.has_value())
    {
        (void)renderPipeline_->loop();
    }
}

void App::loop()
{
    (void)start();
}

bool App::ensureRenderTaskRegistered()
{
    if (tasks_.hasTask(RenderTaskName))
    {
        return true;
    }

    return tasks_.registerTask(
        std::string(RenderTaskName), std::string(RenderTaskOwner),
        [this](TaskContext& taskContext)
        {
            const TaskContext::TickCount tickPeriod = taskContext.millisecondsToTicks(render::RenderTickPeriodMs);
            TaskContext::TickCount lastWakeTime = taskContext.currentTickCount();

            while (!taskContext.stopRequested())
            {
                taskContext.delayUntil(lastWakeTime, tickPeriod);
                runRenderIteration();
            }
        },
        RenderTaskStackSize, RenderTaskPriority, KernelTaskCore::Core1);
}

bool App::registerKernelOutputTypes()
{
    if (outputFactory_.findDescriptor(debugOnlyOutputTypeDescriptor_.type()) != nullptr)
    {
        return true;
    }

    return outputFactory_.registerOutputType(debugOnlyOutputTypeDescriptor_);
}

ConfigurationManager& App::configurationManager()
{
    return configurationManager_;
}

HardwareManager& App::hardwareManager()
{
    return hardwareManager_;
}

PaletteCatalogStore& App::palettes()
{
    return *services_->find<PaletteCatalogStore>(ServiceRegistry::PaletteCatalogStoreServiceTag);
}

SceneManager& App::scenes()
{
    return sceneManager_;
}

PresetValueStore& App::presetValueStore()
{
    return presetValueStore_;
}

EffectManager& App::effects()
{
    return *services_->find<EffectManager>(ServiceRegistry::EffectManagerServiceTag);
}

RenderingManager& App::renderingManager()
{
    return renderingManager_;
}

SceneApplicationService& App::sceneApplicationService()
{
    return sceneApplicationService_;
}

SystemControlService& App::systemControlService()
{
    return systemControlService_;
}

OutputFactory& App::outputFactory()
{
    return outputFactory_;
}

RenderPipeline& App::renderPipeline()
{
    return *renderPipeline_;
}

Tasks& App::tasks()
{
    return tasks_;
}

Logger& App::logger()
{
    return *logger_;
}

void App::refreshServices(ServiceRegistry& services) const
{
    services.set(ServiceRegistry::ConfigurationManagerServiceTag,
                 const_cast<ConfigurationManager*>(&configurationManager_));
    if (services.find<IFindEffectRegistrations>(ServiceRegistry::IFindEffectRegistrationsServiceTag) == nullptr)
    {
        services.set(ServiceRegistry::IFindEffectRegistrationsServiceTag,
                     const_cast<DefaultEffectRegistrationProvider*>(&effectRegistrationProvider_));
    }
    if (services.find<ICreatePalettes>(ServiceRegistry::ICreatePalettesServiceTag) == nullptr)
    {
        services.set(ServiceRegistry::ICreatePalettesServiceTag,
                     const_cast<DefaultPaletteCreator*>(&paletteCreator_));
    }
    services.set(ServiceRegistry::SceneManagerServiceTag, const_cast<SceneManager*>(&sceneManager_));
    services.set(ServiceRegistry::PresetValueStoreServiceTag, const_cast<PresetValueStore*>(&presetValueStore_));
    services.set(ServiceRegistry::HardwareManagerServiceTag, const_cast<HardwareManager*>(&hardwareManager_));
    services.set(ServiceRegistry::RenderingManagerServiceTag, const_cast<RenderingManager*>(&renderingManager_));
    services.set(ServiceRegistry::SceneApplicationServiceTag,
                 const_cast<SceneApplicationService*>(&sceneApplicationService_));
    services.set(ServiceRegistry::SystemControlServiceTag, const_cast<SystemControlService*>(&systemControlService_));
    services.set(ServiceRegistry::OutputFactoryServiceTag, const_cast<OutputFactory*>(&outputFactory_));
    services.set(ServiceRegistry::RenderPipelineServiceTag,
                 renderPipeline_.has_value() ? const_cast<RenderPipeline*>(&*renderPipeline_) : nullptr);
    services.set(ServiceRegistry::TasksServiceTag, const_cast<Tasks*>(&tasks_));
    services.set(ServiceRegistry::LoggerServiceTag, logger_);
}

void App::shutdownModules()
{
    if (!modulesStarted_ || modulesShutdown_)
    {
        started_ = false;
        return;
    }

    refreshServices(*services_);
    moduleManager_.shutdown(*services_);
    renderPipeline_.reset();
    refreshServices(*services_);
    modulesShutdown_ = true;
    modulesStarted_ = false;
    started_ = false;
}

} // namespace lumalink