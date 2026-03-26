#include "platform/arduino/ArduinoByteStreamAdapter.h"

#include <algorithm>

namespace PicoLED
{

ArduinoByteStreamAdapter::ArduinoByteStreamAdapter(arduino::Stream& stream) : stream_(stream)
{
}

std::size_t ArduinoByteStreamAdapter::available()
{
    return static_cast<std::size_t>((std::max)(stream_.available(), 0));
}

int ArduinoByteStreamAdapter::read()
{
    return stream_.read();
}

int ArduinoByteStreamAdapter::peek()
{
    return stream_.peek();
}

std::size_t ArduinoByteStreamAdapter::write(std::span<const std::uint8_t> buffer)
{
    if (buffer.empty())
    {
        return 0;
    }

    return stream_.write(buffer.data(), buffer.size());
}

void ArduinoByteStreamAdapter::flush()
{
    // The serial transport does not require a blocking flush contract here,
    // and the native Arduino shim does not expose one.
}

} // namespace PicoLED