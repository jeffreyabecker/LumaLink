#pragma once

#include <memory>

#include "platform/IByteStream.h"

namespace PicoLED
{

[[nodiscard]] std::unique_ptr<IByteChannel> createArduinoSerialByteChannel();

} // namespace PicoLED