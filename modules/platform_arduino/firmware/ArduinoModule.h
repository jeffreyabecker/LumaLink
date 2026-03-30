#pragma once

#include <memory>

#include "module/Module.h"
#include "platform/ITransportFactory.h"

namespace PicoLED
{

class ArduinoModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "platform.arduino";

    ArduinoModule();

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services);

  private:
    std::unique_ptr<ITransportFactory> transportFactory_{};
    bool registered_ = false;
};

} // namespace PicoLED
