#include "App.h"

#include "LumaLinkBuild.h"

#include "ConfigurationManager.h"
#include "DeviceConfig.h"
#include "HardwareManager.h"
#include "ICreateRenderingResources.h"
#include "IRuntime.h"
#include "RenderingManager.h"
#include "SystemControlService.h"
#include "Tasks.h"
#include "ThreadSafeQueue.h"
#include "modules/http/firmware/ServiceTags.h"
#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"
#include "modules/presets/firmware/PresetValueStore.h"
#include "render/RenderCommand.h"
#include "render/RenderPipeline.h"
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
static constexpr std::string_view RenderCommandQueueTag = "app.render-command-queue";

template <typename T> T& requireService(ServiceRegistry& services, const std::string_view tag)
{
    return services.findRequired<T>(tag);
}

} // namespace

App::App(ServiceRegistry& services)
    : logger_(services.findRequired<Logger>(service_tags::Logger)), services_(&services), moduleManager_()
{
    (void)services.findRequired<lumalink::platform::filesystem::IFileSystem>(service_tags::FileSystem);
    (void)services.findRequired<IRuntime>(service_tags::Runtime);
    (void)services.findRequired<uint16_t>(service_tags::HttpListenPort);
    (void)services.findRequired<std::string>(service_tags::ConfigPath);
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
    setupDependencies(*services_);

    (void)initializeModules(moduleManager_, logger_);

    (void)ensureRenderTaskRegistered();
    (void)registerKernelOutputTypes();

    (void)moduleManager_.initialize(*services_);

    (void)requireService<HardwareManager>(*services_, service_tags::HardwareManager).begin();
    (void)requireService<RenderingManager>(*services_, service_tags::RenderingManager).begin();

    (void)moduleManager_.configure(*services_);

    started_ = false;
    modulesStarted_ = false;
    modulesShutdown_ = false;

    const DeviceConfig& deviceConfig = StaticDeviceConfig;

    logger_.info("Device name: {}", deviceConfig.name);
}

bool App::start()
{
    if (started_)
    {
        return true;
    }

    (void)services_->findRequired<ThreadSafeQueue<RenderCommandBatch>>(RenderCommandQueueTag);

    if (!moduleManager_.start(*services_))
    {
        modulesStarted_ = true;
        modulesShutdown_ = false;
        shutdownModules();
        return false;
    }

    (void)services_->findRequired<ICreateRenderingResources>(service_tags::ICreateRenderingResources);
    (void)services_->findRequired<Logger>(service_tags::Logger);

    // Materialize the render pipeline after module startup so modules can override resources first.
    (void)services_->find<RenderPipeline>(service_tags::RenderPipeline);
    

    if (!requireService<Tasks>(*services_, service_tags::Tasks).startAll())
    {
        requireService<Tasks>(*services_, service_tags::Tasks).requestStop();
        requireService<Tasks>(*services_, service_tags::Tasks).join();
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
    requireService<Tasks>(*services_, service_tags::Tasks).requestStop();
}

void App::join()
{
    requireService<Tasks>(*services_, service_tags::Tasks).join();
    shutdownModules();
}

void App::runRenderIteration()
{
    if (auto* pipeline = services_->find<RenderPipeline>(service_tags::RenderPipeline))
    {
        (void)pipeline->loop();
    }
}

void App::loop()
{
    (void)start();
}

ServiceRegistry& App::services()
{
    return *services_;
}

bool App::ensureRenderTaskRegistered()
{
    auto& taskRegistry = requireService<Tasks>(*services_, service_tags::Tasks);
    if (taskRegistry.hasTask(RenderTaskName))
    {
        return true;
    }

    return taskRegistry.registerTask(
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
    auto& renderingResources =
        services_->findRequired<ICreateRenderingResources>(service_tags::ICreateRenderingResources);

    if (renderingResources.findOutputDescriptor(debugOnlyOutputTypeDescriptor_.type()) != nullptr)
    {
        return true;
    }

    return renderingResources.registerOutputType(debugOnlyOutputTypeDescriptor_);
}

void App::setupDependencies(ServiceRegistry& services) const
{
    services.registerService<ConfigurationManager, lumalink::platform::filesystem::IFileSystem, std::string>(
        service_tags::ConfigurationManager, {service_tags::FileSystem, service_tags::ConfigPath});
    services.set(service_tags::ICreateRenderingResources,
                 defaultFactory<ICreateRenderingResources, DefaultRenderingResourcesProvider>());

    services.set(RenderCommandQueueTag,
                 std::function<std::shared_ptr<ThreadSafeQueue<RenderCommandBatch>>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& runtime = registry.findRequired<IRuntime>(service_tags::Runtime);
                         auto queue = runtime.createRenderCommandQueue();
                         return std::shared_ptr<ThreadSafeQueue<RenderCommandBatch>>(std::move(queue));
                     }});

    services.set(service_tags::Logger, logger_);

    services.registerService<HardwareManager>(service_tags::HardwareManager, {});
    services.registerService<RenderingManager, ConfigurationManager, ThreadSafeQueue<RenderCommandBatch>>(
        service_tags::RenderingManager, {service_tags::ConfigurationManager, RenderCommandQueueTag});

    services.registerService<SystemControlService, RenderingManager, HardwareManager, IRuntime>(
        service_tags::SystemControl,
        {service_tags::RenderingManager, service_tags::HardwareManager, service_tags::Runtime});
    services.registerService<Tasks, IRuntime>(service_tags::Tasks, {service_tags::Runtime});
    services.registerService<RenderPipeline, ThreadSafeQueue<RenderCommandBatch>, ICreateRenderingResources, Logger>(
        service_tags::RenderPipeline,
        {RenderCommandQueueTag, service_tags::ICreateRenderingResources, service_tags::Logger});

    services.set(service_tags::Logger, logger_);
}

void App::shutdownModules()
{
    if (!modulesStarted_ || modulesShutdown_)
    {
        started_ = false;
        return;
    }

    moduleManager_.shutdown(*services_);
    modulesShutdown_ = true;
    modulesStarted_ = false;
    started_ = false;
}

} // namespace lumalink