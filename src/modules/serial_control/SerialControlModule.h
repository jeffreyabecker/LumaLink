#pragma once

#include <memory>
#include <string>

#include "module/Module.h"
#include "platform/IByteStream.h"

namespace PicoLED
{

namespace MsgBus
{
class MessageBus;
}

class Logger;

#ifndef NATIVE_BUILD
class SerialControlStreamFramer;
#endif

class SerialControlModule : public Module
{
  public:
    SerialControlModule();
    ~SerialControlModule() override;

    bool initialize(ServiceRegistry& services);
    bool configure(ServiceRegistry& services);

  private:
    void runIoLoop();

#ifndef NATIVE_BUILD
    void pollSerialIo();
    void processBufferedFrame(std::string_view messageId, std::string_view messageEnvelope);

    std::unique_ptr<SerialControlStreamFramer> streamFramer_{};
    std::unique_ptr<IByteChannel> serialTransport_{};

    static constexpr std::string_view SerialSource = "serial";
#endif

    Logger* logger_ = nullptr;
    MsgBus::MessageBus* messageBus_ = nullptr;
};

} // namespace PicoLED