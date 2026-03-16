#pragma once

#include <string>

#include "module/Module.h"

namespace PicoLED
{

class Kernel;

class SerialControlModule : public Module
{
  public:
    SerialControlModule();
    ~SerialControlModule() override;

    bool setup(Kernel& kernel) override;
    bool begin(Kernel& kernel) override;

  private:
    void runIoLoop(Kernel& kernel);

#ifndef NATIVE_BUILD
    void pollSerialIo(Kernel& kernel);
    void processBufferedFrame();

    std::string buffer_{};
    bool droppingFrame_ = false;
#endif
};

} // namespace PicoLED