#include "App.h"

#include <stop_token>

#include "PicoLedBuild.h"

#include "config/DeviceConfig.h"
#include "module/ModuleRegistry.h"
#include "render/RenderTiming.h"

#if PICOLED_PLATFORM_ARDUINO
#include <FreeRTOS.h>
#include <task.h>
#elif PICOLED_PLATFORM_NATIVE
#include <chrono>
#include <thread>
#endif

namespace PicoLED
{

namespace
{

#ifndef PICOLED_RENDER_TASK_STACK_SIZE
#define PICOLED_RENDER_TASK_STACK_SIZE (4096)
#endif
static constexpr uint32_t RenderTaskStackSize = PICOLED_RENDER_TASK_STACK_SIZE;

#ifndef PICOLED_RENDER_TASK_PRIORITY
#define PICOLED_RENDER_TASK_PRIORITY (5)
#endif
static constexpr uint32_t RenderTaskPriority = PICOLED_RENDER_TASK_PRIORITY;

static constexpr std::string_view RenderTaskName = "render.loop";
static constexpr std::string_view RenderTaskOwner = "App";

void pauseRenderLoop()
{
#if PICOLED_PLATFORM_ARDUINO
    vTaskDelay(pdMS_TO_TICKS(Render::RenderTickPeriodMs));
#elif PICOLED_PLATFORM_NATIVE
    std::this_thread::sleep_for(std::chrono::milliseconds(Render::RenderTickPeriodMs));
#endif
}

} // namespace

App::App(const AppDependencies& dependencies)
    : logger_(&dependencies.logger), filesystem_(&dependencies.filesystem),
      runtimeControl_(dependencies.runtimeControl), httpListenPort_(dependencies.httpListenPort),
      configurationManager_(dependencies.filesystem, dependencies.configPath), hardwareManager_(configurationManager_),
      paletteManager_(dependencies.filesystem), sceneManager_(dependencies.filesystem),
      presetValueStore_(dependencies.filesystem), effectManager_(), renderingManager_(configurationManager_),
      sceneApplicationService_(sceneManager_, effectManager_, renderingManager_, dependencies.runtimeControl),
      systemControlService_(renderingManager_, hardwareManager_, dependencies.runtimeControl), outputFactory_(logger_),
      renderPipeline_(renderCommandQueue_, outputFactory_, &effectManager_, &paletteManager_, logger_),
      tasks_(dependencies.taskRuntime), moduleManager_()
{
    renderingManager_.bindEffectManager(effectManager_);
    renderingManager_.bindOutputFactory(outputFactory_);
    renderingManager_.bindRenderCommandQueue(renderCommandQueue_);
}

App::App(Logger& logger, IFileSystem& filesystem, const char* configPath)
    : App(AppDependencies{logger, filesystem, configPath, nullptr, nullptr, 80})
{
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

    services_ = ServiceRegistry{};
    refreshServices(services_);
    (void)moduleManager_.initialize(services_);

    (void)configurationManager_.begin();
    (void)hardwareManager_.begin();
    (void)paletteManager_.begin();
    (void)sceneManager_.begin();
    (void)presetValueStore_.begin();
    (void)renderingManager_.begin();

    refreshServices(services_);
    (void)moduleManager_.configure(services_);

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

    refreshServices(services_);
    if (!moduleManager_.start(services_))
    {
        modulesStarted_ = true;
        modulesShutdown_ = false;
        shutdownModules();
        return false;
    }

    if (!tasks_.startAll())
    {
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
    (void)renderPipeline_.loop();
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
        [this](std::stop_token stopToken)
        {
            while (!stopToken.stop_requested())
            {
                runRenderIteration();
                pauseRenderLoop();
            }
        },
        RenderTaskStackSize, RenderTaskPriority, KernelTaskCore::Core1);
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
    return paletteManager_;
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
    return effectManager_;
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
    return renderPipeline_;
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
    services.set(ServiceRegistry::EffectManagerServiceTag, const_cast<EffectManager*>(&effectManager_));
    services.set(ServiceRegistry::PaletteCatalogStoreServiceTag, const_cast<PaletteCatalogStore*>(&paletteManager_));
    services.set(ServiceRegistry::SceneManagerServiceTag, const_cast<SceneManager*>(&sceneManager_));
    services.set(ServiceRegistry::PresetValueStoreServiceTag, const_cast<PresetValueStore*>(&presetValueStore_));
    services.set(ServiceRegistry::HardwareManagerServiceTag, const_cast<HardwareManager*>(&hardwareManager_));
    services.set(ServiceRegistry::RenderingManagerServiceTag, const_cast<RenderingManager*>(&renderingManager_));
    services.set(ServiceRegistry::SceneApplicationServiceTag,
                 const_cast<SceneApplicationService*>(&sceneApplicationService_));
    services.set(ServiceRegistry::SystemControlServiceTag, const_cast<SystemControlService*>(&systemControlService_));
    services.set(ServiceRegistry::OutputFactoryServiceTag, const_cast<OutputFactory*>(&outputFactory_));
    services.set(ServiceRegistry::RenderPipelineServiceTag, const_cast<RenderPipeline*>(&renderPipeline_));
    services.set(ServiceRegistry::TasksServiceTag, const_cast<Tasks*>(&tasks_));
    services.set(ServiceRegistry::LoggerServiceTag, logger_);
    services.set(ServiceRegistry::FileSystemServiceTag, filesystem_);
    services.set(ServiceRegistry::RuntimeControlServiceTag, runtimeControl_);
    services.set<uint16_t>(ServiceRegistry::HttpListenPortServiceTag, const_cast<uint16_t&>(httpListenPort_));
}

void App::shutdownModules()
{
    if (!modulesStarted_ || modulesShutdown_)
    {
        started_ = false;
        return;
    }

    refreshServices(services_);
    moduleManager_.shutdown(services_);
    modulesShutdown_ = true;
    modulesStarted_ = false;
    started_ = false;
}

} // namespace PicoLED