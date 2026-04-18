#pragma once

#include <cstdint>
#include <ranges>
#include <string>
#include <string_view>

#include "LumaLinkBuild.h"
#include "DebugOnlyOutput.h"
#include "module/ModuleManager.h"
#include "Logger.h"

namespace lw::platform::filesystem
{
class IFileSystem;
}

namespace lumalink
{

class App
{
  public:
    explicit App(ServiceRegistry& services);

    bool add(ModuleRegistration registration);
    ModuleManager::ModuleRange modules() const;
    Module* findModule(std::string_view name) const;

    void setUp();
    bool start();
    void requestStop();
    void join();
    void loop();
    ServiceRegistry& services();

  private:
    void runRenderIteration();
    bool ensureRenderTaskRegistered();
    bool registerKernelOutputTypes();
    void setupDependencies(ServiceRegistry& services) const;
    void shutdownModules();

    Logger& logger_;
    ServiceRegistry* services_ = nullptr;
    DebugOnlyOutputTypeDescriptor debugOnlyOutputTypeDescriptor_{};
    ModuleManager moduleManager_{};
    bool started_ = false;
    bool modulesStarted_ = false;
    bool modulesShutdown_ = false;
};

extern App app;

} // namespace lumalink