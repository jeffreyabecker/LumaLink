#pragma once

#include <string_view>

#include "module/Module.h"
#include "DebugOnlyOutput.h"
namespace lumalink
{

class AppModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "app";

    AppModule();
    ~AppModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    bool createRenderTask(ServiceRegistry& services);
    DebugOnlyOutputTypeDescriptor debugOnlyOutputTypeDescriptor_{};
};

} // namespace lumalink