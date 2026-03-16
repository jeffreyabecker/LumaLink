#pragma once

#include <memory>

#include "module/Module.h"

namespace PicoLED
{

class Kernel;
class SerialControlModuleState;

class SerialControlModule : public Module
{
  public:
    SerialControlModule();
    ~SerialControlModule() override;

    bool setup(Kernel& kernel) override;
    bool begin(Kernel& kernel) override;

  private:
    std::unique_ptr<SerialControlModuleState> state_;
};

} // namespace PicoLED