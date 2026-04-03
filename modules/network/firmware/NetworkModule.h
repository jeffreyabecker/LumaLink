#pragma once

#include <memory>

#include "module/Module.h"
#include "platform/ITransportFactory.h"

namespace PicoLED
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

    std::unique_ptr<ITransportFactory> transportFactory_{};
};

} // namespace PicoLED
