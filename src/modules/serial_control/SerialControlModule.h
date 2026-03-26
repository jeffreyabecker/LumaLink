#pragma once

#include <memory>
#include <string>

#include "PicoLedBuild.h"
#include "module/Module.h"
#include "platform/IByteStream.h"

namespace PicoLED
{

namespace MsgBus
{
class MessageBus;
}

class Logger;

#if PICOLED_PLATFORM_ARDUINO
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

#if PICOLED_PLATFORM_ARDUINO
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