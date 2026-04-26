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
#include "render/RenderCommand.h"
#include "render/RenderPipeline.h"
#include <cassert>
#include <module/ModuleRegistry.h>
#include "AppModule.h"

namespace lumalink
{

App::App(ServiceRegistry& services)
        : logger_(services.findRequired<ILoggerFactory>(service_tags::LoggerFactory).createLogger("core.app")),
            services_(&services),
            runtime_(services.findRequired<IRuntime>(service_tags::Runtime)), moduleManager_()
{
    (void)services.findRequired<lumalink::platform::filesystem::IFileSystem>(service_tags::FileSystem);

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
    moduleManager_.add(ModuleRegistration::create<AppModule>());
    // This function does not actually call module initialize functions, but it does need to be called before module initialization
    // so modules can find services during their initialization.
    // Generated module registry expects a `Logger&` for module initialization.
    (void)initializeModules(moduleManager_, logger_);

    if (!moduleManager_.initialize(*services_))
    {
        std::string reason = "Module initialization failed during app setup stage: Initialize";
        runtime_.abort(reason);
        return;
    }
    if (!moduleManager_.configure(*services_))
    {
        std::string reason = "Module initialization failed during app setup stage: Configure";
        runtime_.abort(reason);
        return;
    }
    started_ = false;
    modulesStarted_ = false;
    modulesShutdown_ = false;

    const DeviceConfig& deviceConfig = StaticDeviceConfig;

    logger_.log<LogLevel::Info>("Device name: {}", deviceConfig.name);
}

bool App::start()
{
    if (started_)
    {
        return true;
    }

    if (!moduleManager_.start(*services_))
    {
        modulesStarted_ = true;
        modulesShutdown_ = false;
        shutdownModules();
        return false;
    }

    auto& tasks = services_->findRequired<Tasks>(service_tags::Tasks);

    if (!tasks.startAll())
    {
        tasks.requestStop();
        tasks.join();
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
    auto& tasks = services_->findRequired<Tasks>(service_tags::Tasks);
    tasks.requestStop();
}

void App::join()
{
    auto& tasks = services_->findRequired<Tasks>(service_tags::Tasks);
    tasks.join();
    shutdownModules();
}

ServiceRegistry& App::services()
{
    return *services_;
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