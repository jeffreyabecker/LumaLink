#pragma once

#include <string>
#include <string_view>

namespace PicoLED
{

class Kernel;

class SerialControlModuleState
{
  public:
    void bind(Kernel& kernel);
    [[nodiscard]] bool registerIoTask(Kernel& kernel, std::string_view owner);
    static void taskEntryPoint(void* context);

  private:
#ifndef NATIVE_BUILD
    void pollSerialIo();
    void processBufferedFrame();

    std::string buffer_;
    bool droppingFrame_ = false;
#endif

    Kernel* kernel_ = nullptr;
};

} // namespace PicoLED