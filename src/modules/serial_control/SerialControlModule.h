#pragma once

#include <memory>
#include <string>

#include "module/Module.h"

namespace PicoLED
{

class Kernel;

#ifndef NATIVE_BUILD
class SerialControlStreamFramer;
#endif

class SerialControlModule : public Module
{
  public:
    SerialControlModule();
    ~SerialControlModule() override;

    bool initialize(Kernel& kernel) override;
    bool configure(Kernel& kernel) override;
    bool run(Kernel& kernel) override;

  private:
    void runIoLoop(Kernel& kernel);

#ifndef NATIVE_BUILD
    void pollSerialIo(Kernel& kernel);
    void processBufferedFrame(Kernel& kernel, std::string_view messageId, std::string_view messageEnvelope);

    std::unique_ptr<SerialControlStreamFramer> streamFramer_{};

    static constexpr std::string_view SerialSource = "serial";
#endif
};

} // namespace PicoLED