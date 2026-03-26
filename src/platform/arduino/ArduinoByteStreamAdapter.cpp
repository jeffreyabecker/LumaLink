#include "platform/arduino/ArduinoByteStreamAdapter.h"

#include <algorithm>

namespace PicoLED
{

ArduinoByteStreamAdapter::ArduinoByteStreamAdapter(arduino::Stream& stream) : stream_(stream)
{
}

AvailableResult ArduinoByteStreamAdapter::available()
{
    return AvailableBytes(static_cast<std::size_t>((std::max)(stream_.available(), 0)));
}

std::size_t ArduinoByteStreamAdapter::read(const HttpServerAdvanced::span<std::uint8_t> buffer)
{
    if (buffer.empty())
    {
        return 0;
    }

    const int value = stream_.read();
    if (value < 0)
    {
        return 0;
    }

    buffer[0] = static_cast<std::uint8_t>(value);
    return 1;
}

std::size_t ArduinoByteStreamAdapter::peek(const HttpServerAdvanced::span<std::uint8_t> buffer)
{
    if (buffer.empty())
    {
        return 0;
    }

    const int value = stream_.peek();
    if (value < 0)
    {
        return 0;
    }

    buffer[0] = static_cast<std::uint8_t>(value);
    return 1;
}

std::size_t ArduinoByteStreamAdapter::write(const HttpServerAdvanced::span<const std::uint8_t> buffer)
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