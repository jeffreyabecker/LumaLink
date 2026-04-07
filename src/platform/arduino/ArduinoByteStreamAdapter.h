#pragma once

#include <Arduino.h>

#include "platform/IByteStream.h"

namespace PicoLED
{

class ArduinoByteStreamAdapter final : public IByteChannel
{
  public:
    explicit ArduinoByteStreamAdapter(arduino::Stream& stream);

    [[nodiscard]] AvailableResult available() override;
    std::size_t read(lumalink::http::span<std::uint8_t> buffer) override;
    std::size_t peek(lumalink::http::span<std::uint8_t> buffer) override;
    std::size_t write(lumalink::http::span<const std::uint8_t> buffer) override;
    void flush() override;

  private:
    arduino::Stream& stream_;
};

} // namespace PicoLED