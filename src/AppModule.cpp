
#include "AppModule.h"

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
#include "render/RenderCommand.h"
#include "render/RenderPipeline.h"
#include <cassert>
#include <module/ModuleRegistry.h>
#include "AppModule.h"
namespace lumalink
{

AppModule::AppModule() : Module(ModuleName, false)
{
}

AppModule::~AppModule() = default;

bool AppModule::initialize(ServiceRegistry& services)
{
    services.registerService<ConfigurationManager, lumalink::platform::filesystem::IFileSystem, std::string>(
        service_tags::ConfigurationManager, {service_tags::FileSystem, service_tags::ConfigPath});
    services.set(service_tags::ICreateRenderingResources,
                 defaultFactory<ICreateRenderingResources, DefaultRenderingResourcesProvider>());

    services.set(service_tags::RenderCommandQueue,
                 std::function<std::shared_ptr<ThreadSafeQueue<RenderCommandBatch>>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& runtime = registry.findRequired<IRuntime>(service_tags::Runtime);
                         auto queue = runtime.createRenderCommandQueue();
                         return std::shared_ptr<ThreadSafeQueue<RenderCommandBatch>>(std::move(queue));
                     }});

    services.registerService<HardwareManager>(service_tags::HardwareManager, {});
    services.registerService<RenderingManager, ConfigurationManager, ThreadSafeQueue<RenderCommandBatch>>(
        service_tags::RenderingManager, {service_tags::ConfigurationManager, service_tags::RenderCommandQueue});

    services.registerService<SystemControlService, RenderingManager, HardwareManager, IRuntime>(
        service_tags::SystemControl,
        {service_tags::RenderingManager, service_tags::HardwareManager, service_tags::Runtime});
    services.registerService<Tasks, IRuntime>(service_tags::Tasks, {service_tags::Runtime});
    services.registerService<RenderPipeline, ThreadSafeQueue<RenderCommandBatch>, ICreateRenderingResources,
                             ILoggerFactory>(
        service_tags::RenderPipeline,
        {service_tags::RenderCommandQueue, service_tags::ICreateRenderingResources, service_tags::LoggerFactory});

    return true;
}

bool AppModule::configure(ServiceRegistry& services)
{
    auto& createRenderingResources =
        services.findRequired<ICreateRenderingResources>(service_tags::ICreateRenderingResources);
    if (createRenderingResources.findOutputDescriptor(debugOnlyOutputTypeDescriptor_.type()) == nullptr)
    {
        if (!createRenderingResources.registerOutputType(debugOnlyOutputTypeDescriptor_))
        {
            return false;
        }
    }
    OutputDefinitionCodec::bindOutputTypes(&createRenderingResources);
    (void)services.findRequired<HardwareManager>(service_tags::HardwareManager).begin();
    (void)services.findRequired<RenderingManager>(service_tags::RenderingManager).begin();
    return true;
}

bool AppModule::start(ServiceRegistry& services)
{
    //Render Task Creation is here so it can be after module start but before the main loop starts, to ensure it's
    //running for the main loop and also to allow modules to register any output types before the render task starts.
    if (!createRenderTask(services))
    {
        return false;
    }
    (void)services;
    return true;
}

void AppModule::shutdown(ServiceRegistry& services)
{
    (void)services;
}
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
static constexpr std::string_view RenderTaskOwner = "app";

} // namespace

bool AppModule::createRenderTask(ServiceRegistry& services)
{
    auto& taskRegistry = services.findRequired<Tasks>(service_tags::Tasks);
    if (taskRegistry.hasTask(RenderTaskName))
    {
        return true;
    }
    auto& pipeline = services.findRequired<RenderPipeline>(service_tags::RenderPipeline);
    return taskRegistry.registerTask(
        std::string(RenderTaskName), std::string(RenderTaskOwner),
        [pipeline = &pipeline](TaskContext& taskContext)
        {
            const TaskContext::TickCount tickPeriod = taskContext.millisecondsToTicks(render::RenderTickPeriodMs);
            TaskContext::TickCount lastWakeTime = taskContext.currentTickCount();

            while (!taskContext.stopRequested())
            {
                pipeline->loop();
                taskContext.delayUntil(lastWakeTime, tickPeriod);
            }
        },
        RenderTaskStackSize, RenderTaskPriority, KernelTaskCore::Core1);
}
} // namespace lumalink