#pragma once

#include "module/Module.h"

namespace PicoLED
{

class NativeModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "platform.native";

    NativeModule();

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services);

  private:
    bool registered_ = false;
};

} // namespace PicoLED
