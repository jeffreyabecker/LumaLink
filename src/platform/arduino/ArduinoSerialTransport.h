#pragma once

#include <memory>

namespace PicoLED
{

class IByteChannel;

[[nodiscard]] std::unique_ptr<IByteChannel> createArduinoSerialByteChannel();

} // namespace PicoLED