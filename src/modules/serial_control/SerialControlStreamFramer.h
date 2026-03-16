#pragma once

#include <cstdint>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

#include <Arduino.h>

namespace PicoLED
{

class SerialControlStreamFramer
{
  public:
    using FrameHandler = std::function<void(std::string_view messageId, std::string_view messageEnvelope)>;

    SerialControlStreamFramer(arduino::Stream& stream, std::size_t maxFrameBytes)
        : stream_(stream), maxFrameBytes_(maxFrameBytes)
    {
    }

    void poll(const FrameHandler& handler);
    [[nodiscard]] arduino::Stream& stream() { return stream_; }
    void reset();

  private:
    enum class ParsePhase : uint8_t
    {
        MessageId,
        MessageEnvelope,
        Terminator,
    };

    void completeLine(const FrameHandler& handler);
    void completeDroppedLine();
    void clearCurrentFrame();
    void beginDroppingFrame();
    [[nodiscard]] bool canAppendCharacter() const;

    arduino::Stream& stream_;
    std::size_t maxFrameBytes_ = 0;
    ParsePhase parsePhase_ = ParsePhase::MessageId;
    std::string lineBuffer_{};
    std::string messageId_{};
    std::string messageEnvelope_{};
    bool droppingFrame_ = false;
};

} // namespace PicoLED
