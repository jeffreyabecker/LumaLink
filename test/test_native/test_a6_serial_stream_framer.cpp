#if !defined(PICOLED_EXCLUDE_NATIVE_SERIAL_STREAM_FRAMER_TEST)

#include "../support/include/ConsolidatedNativeSuite.h"

#include <string>
#include <vector>

#include <unity.h>

#include "modules/serial_control/firmware/SerialControlStreamFramer.h"

namespace
{

class FakeStream : public PicoLED::IByteChannel
{
  public:
    explicit FakeStream(std::string input = {}) : input_(std::move(input)) {}

    PicoLED::AvailableResult available() override { return PicoLED::AvailableBytes(input_.size() - readIndex_); }

    std::size_t read(const HttpServerAdvanced::span<std::uint8_t> buffer) override
    {
        if (buffer.empty() || readIndex_ >= input_.size())
        {
            return 0;
        }

        buffer[0] = static_cast<std::uint8_t>(input_[readIndex_++]);
        return 1;
    }

    std::size_t peek(const HttpServerAdvanced::span<std::uint8_t> buffer) override
    {
        if (buffer.empty() || readIndex_ >= input_.size())
        {
            return 0;
        }

        buffer[0] = static_cast<std::uint8_t>(input_[readIndex_]);
        return 1;
    }

    std::size_t write(const HttpServerAdvanced::span<const std::uint8_t> buffer) override
    {
        if (buffer.empty())
        {
            return 0;
        }

        output_.append(reinterpret_cast<const char*>(buffer.data()), buffer.size());
        return buffer.size();
    }

    void flush() override {}

    [[nodiscard]] const std::string& output() const { return output_; }

  private:
    std::string input_{};
    std::size_t readIndex_ = 0;
    std::string output_{};
};

void test_serial_control_stream_framer_emits_message_id_and_envelope()
{
    FakeStream stream("message.system.get\r\n{\"payload\":{}}\r\n.\r\n");
    PicoLED::SerialControlStreamFramer framer(stream, 256);

    std::vector<std::pair<std::string, std::string>> frames;
    framer.poll([&frames](const std::string_view messageId, const std::string_view messageEnvelope)
                { frames.emplace_back(messageId, messageEnvelope); });

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(frames.size()));
    TEST_ASSERT_EQUAL_STRING("message.system.get", frames[0].first.c_str());
    TEST_ASSERT_EQUAL_STRING("{\"payload\":{}}", frames[0].second.c_str());
}

void test_serial_control_stream_framer_uses_terminator_to_resynchronize_after_oversized_frame()
{
    FakeStream stream(
        "message.oversized\r\n{\"payload\":\"abcdefghijklmnopqrstuvwxyz\"}\r\n.\r\nmessage.ok\r\n{}\r\n.\r\n");
    PicoLED::SerialControlStreamFramer framer(stream, 24);

    std::vector<std::pair<std::string, std::string>> frames;
    framer.poll([&frames](const std::string_view messageId, const std::string_view messageEnvelope)
                { frames.emplace_back(messageId, messageEnvelope); });

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(frames.size()));
    TEST_ASSERT_EQUAL_STRING("message.ok", frames[0].first.c_str());
    TEST_ASSERT_EQUAL_STRING("{}", frames[0].second.c_str());
}

} // namespace

static void localSetUp()
{
}

static void localTearDown()
{
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_serial_control_stream_framer_emits_message_id_and_envelope);
    RUN_TEST(test_serial_control_stream_framer_uses_terminator_to_resynchronize_after_oversized_frame);
    return UNITY_END();
}

int run_test_a6_serial_stream_framer()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}

#endif