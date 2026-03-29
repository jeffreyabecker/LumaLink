#include "modules/serial_control/firmware/SerialControlStreamFramer.h"

namespace PicoLED
{

void SerialControlStreamFramer::poll(const FrameHandler& handler)
{
    while (LegacyAvailableFromResult(stream_.available()) > 0)
    {
        const int value = stream_.read();
        if (value < 0)
        {
            return;
        }

        const char character = static_cast<char>(value);
        if (character == '\r')
        {
            continue;
        }

        if (character == '\n')
        {
            if (droppingFrame_)
            {
                completeDroppedLine();
            }
            else
            {
                completeLine(handler);
            }
            continue;
        }

        if (!canAppendCharacter())
        {
            beginDroppingFrame();
            continue;
        }

        lineBuffer_.push_back(character);
    }
}

void SerialControlStreamFramer::reset()
{
    parsePhase_ = ParsePhase::MessageId;
    lineBuffer_.clear();
    messageId_.clear();
    messageEnvelope_.clear();
    droppingFrame_ = false;
}

void SerialControlStreamFramer::completeLine(const FrameHandler& handler)
{
    switch (parsePhase_)
    {
        case ParsePhase::MessageId:
            if (lineBuffer_.empty() || lineBuffer_ == ".")
            {
                lineBuffer_.clear();
                return;
            }

            messageId_ = std::move(lineBuffer_);
            lineBuffer_.clear();
            parsePhase_ = ParsePhase::MessageEnvelope;
            return;

        case ParsePhase::MessageEnvelope:
            if (lineBuffer_ == ".")
            {
                reset();
                return;
            }

            messageEnvelope_ = std::move(lineBuffer_);
            lineBuffer_.clear();
            parsePhase_ = ParsePhase::Terminator;
            return;

        case ParsePhase::Terminator:
            if (lineBuffer_ == ".")
            {
                handler(messageId_, messageEnvelope_);
                reset();
                return;
            }

            clearCurrentFrame();
            if (!lineBuffer_.empty() && lineBuffer_ != ".")
            {
                messageId_ = std::move(lineBuffer_);
                lineBuffer_.clear();
                parsePhase_ = ParsePhase::MessageEnvelope;
                return;
            }

            lineBuffer_.clear();
            parsePhase_ = ParsePhase::MessageId;
            return;
    }
}

void SerialControlStreamFramer::completeDroppedLine()
{
    if (lineBuffer_ == ".")
    {
        reset();
        return;
    }

    lineBuffer_.clear();
}

void SerialControlStreamFramer::clearCurrentFrame()
{
    messageId_.clear();
    messageEnvelope_.clear();
}

void SerialControlStreamFramer::beginDroppingFrame()
{
    clearCurrentFrame();
    lineBuffer_.clear();
    parsePhase_ = ParsePhase::MessageId;
    droppingFrame_ = true;
}

bool SerialControlStreamFramer::canAppendCharacter() const
{
    return messageId_.size() + messageEnvelope_.size() + lineBuffer_.size() < maxFrameBytes_;
}

} // namespace PicoLED