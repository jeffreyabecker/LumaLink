#pragma once

#include <memory>

#include <LumaLinkPlatform.h>

#include "module/Module.h"

namespace lumalink
{

class NetworkModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "network";

    NetworkModule();

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;

  private:
    void publishServices(ServiceRegistry& services) const;

    std::unique_ptr<lumalink::platform::transport::ITransportFactory> transportFactory_{};
};

} // namespace lumalink
