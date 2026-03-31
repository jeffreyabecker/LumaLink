#pragma once

#include <memory>
#include <vector>

#include "module/Module.h"

namespace PicoLED
{

class OutputTypeDescriptor;

class ArduinoModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "platform.arduino";

    ArduinoModule();
    ~ArduinoModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services);

  private:
    bool registered_ = false;
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors_{};
};

} // namespace PicoLED
