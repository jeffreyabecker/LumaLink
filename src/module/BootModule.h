#pragma once

#include <memory>
#include <vector>

#include "module/Module.h"

namespace PicoLED
{

class Kernel;

class BootModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "boot";

    BootModule();

    // bool boot(Kernel& kernel) override;
    // bool initialize(Kernel& kernel) override;
    // bool configure(Kernel& kernel) override;
    // bool run(Kernel& kernel) override;

    // [[nodiscard]] static bool registerModules(Kernel& kernel);
};

} // namespace PicoLED