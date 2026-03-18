#pragma once

#include "module/Module.h"

namespace PicoLED
{

class Kernel;

class BootModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "boot";

    BootModule();
};

} // namespace PicoLED