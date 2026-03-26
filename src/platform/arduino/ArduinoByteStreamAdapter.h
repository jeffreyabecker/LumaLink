#pragma once

#include <Arduino.h>

#include "platform/IByteStream.h"

namespace PicoLED
{

class ArduinoByteStreamAdapter final : public IByteChannel
{
  public:
    explicit ArduinoByteStreamAdapter(arduino::Stream& stream);

    [[nodiscard]] std::size_t available() override;
    [[nodiscard]] int read() override;
    [[nodiscard]] int peek() override;
    std::size_t write(std::span<const std::uint8_t> buffer) override;
    void flush() override;

  private:
    arduino::Stream& stream_;
};

} // namespace PicoLED