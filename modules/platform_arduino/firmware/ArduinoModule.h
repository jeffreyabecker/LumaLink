#pragma once

#include "module/Module.h"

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
    bool registered_ = false;
};

} // namespace PicoLED
