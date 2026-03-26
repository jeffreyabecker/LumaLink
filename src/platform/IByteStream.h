#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace PicoLED
{

class IByteSource
{
  public:
    virtual ~IByteSource() = default;

    [[nodiscard]] virtual std::size_t available() = 0;
    [[nodiscard]] virtual int read() = 0;
    [[nodiscard]] virtual int peek() = 0;
};

class IByteSink
{
  public:
    virtual ~IByteSink() = default;

    virtual std::size_t write(std::span<const std::uint8_t> buffer) = 0;
    virtual void flush() = 0;

    std::size_t write(std::string_view text)
    {
        return write(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
    }
};

class IByteChannel : public IByteSource, public IByteSink
{
  public:
    ~IByteChannel() override = default;
};

} // namespace PicoLED