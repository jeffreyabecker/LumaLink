#pragma once

#include <cstdint>
#include <expected>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "buses/ReferenceBus.h"
#include "colors/Color.h"
#include "module/OutputTypeDescriptor.h"
#include "msgbus/rendering/RenderingJsonSupport.h"
#include "protocols/Ws2812xProtocol.h"
#include "transports/Transports.h"

namespace PicoLED
{

namespace NativeOutputTypeDescriptors
{

namespace Detail
{

using OneWireRgbcwProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgbcw8Color>;

inline constexpr const char* NativePrintChannelOrder = "RGBWC";

inline std::mutex NativeOutputConsoleMutex;

struct NativePrintStripConfig
{
    std::string key;
    uint32_t length = 1;
};

[[nodiscard]] inline std::string escapeJsonString(const std::string_view value)
{
    std::string escaped;
    escaped.reserve(value.size());

    for (const char ch : value)
    {
        switch (ch)
        {
            case '\\':
                escaped += "\\\\";
                break;
            case '"':
                escaped += "\\\"";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += ch;
                break;
        }
    }

    return escaped;
}

template <typename TProtocol>
[[nodiscard]] inline typename TProtocol::SettingsType
normalizeProtocolSettings(typename TProtocol::SettingsType settings)
{
    using SettingsType = typename TProtocol::SettingsType;

    if constexpr (requires(SettingsType value) { SettingsType::template normalizeForColor<Color>(value); })
    {
        return SettingsType::template normalizeForColor<Color>(std::move(settings));
    }

    return settings;
}

template <typename TProtocol, typename TTransport>
[[nodiscard]] inline std::unique_ptr<lw::protocols::IProtocol<Color>>
makeProtocol(const uint32_t pixelCount, typename TProtocol::SettingsType settings, TTransport& transport)
{
    const uint16_t protocolPixelCount =
        static_cast<uint16_t>(std::min<uint32_t>(pixelCount, std::numeric_limits<uint16_t>::max()));

    if constexpr (std::is_constructible_v<TProtocol, uint16_t, typename TProtocol::SettingsType>)
    {
        return std::make_unique<TProtocol>(protocolPixelCount, std::move(settings));
    }

    if constexpr (std::is_constructible_v<TProtocol, uint16_t, typename TProtocol::SettingsType, TTransport&>)
    {
        return std::make_unique<TProtocol>(protocolPixelCount, std::move(settings), transport);
    }

    return nullptr;
}

class NativeConsoleWritable
{
  public:
    void beginFrame(const std::string_view outputKey)
    {
        outputKey_.assign(outputKey);
        payload_.clear();
        frameActive_ = true;
    }

    size_t write(const uint8_t* data, const size_t length)
    {
        if (!frameActive_ || data == nullptr || length == 0)
        {
            return 0;
        }

        payload_.append(reinterpret_cast<const char*>(data), length);
        return length;
    }

    void endFrame()
    {
        if (!frameActive_)
        {
            return;
        }

        std::scoped_lock lock(NativeOutputConsoleMutex);
        std::cout << "{\"type\":\"native-output-frame\",\"output\":\"" << escapeJsonString(outputKey_)
                  << "\",\"kind\":\"strip\",\"encoding\":\"hex\",\"payload\":\"" << escapeJsonString(payload_) << "\"}"
                  << std::endl;

        payload_.clear();
        frameActive_ = false;
    }

  private:
    std::string outputKey_{};
    std::string payload_{};
    bool frameActive_ = false;
};

class NativeConsoleTransport final : public lw::transports::ITransport
{
  public:
    explicit NativeConsoleTransport(std::string outputKey)
        : outputKey_(std::move(outputKey)), transport_(makeSettings(writable_))
    {
    }

    void begin() override { transport_.begin(); }

    void beginTransaction() override
    {
        writable_.beginFrame(outputKey_);
        transport_.beginTransaction();
    }

    void transmitBytes(lw::span<uint8_t> data) override { transport_.transmitBytes(data); }

    void endTransaction() override
    {
        transport_.endTransaction();
        writable_.endFrame();
    }

    [[nodiscard]] bool isReadyToUpdate() const override { return transport_.isReadyToUpdate(); }

  private:
    [[nodiscard]] static lw::transports::PrintTransportSettingsT<NativeConsoleWritable>
    makeSettings(NativeConsoleWritable& writable)
    {
        lw::transports::PrintTransportSettingsT<NativeConsoleWritable> settings{};
        settings.output = &writable;
        settings.asciiOutput = true;
        settings.debugOutput = false;
        settings.identifier = nullptr;
        return settings;
    }

    NativeConsoleWritable writable_{};
    std::string outputKey_{};
    lw::transports::PrintTransportT<NativeConsoleWritable> transport_;
};

[[nodiscard]] inline std::expected<NativePrintStripConfig, MsgBus::MessageDispatchError>
parseNativePrintStripConfig(JsonObjectConst config, const std::string_view expectedType)
{
    using namespace MsgBus::Rendering::Detail;

    const std::string_view type = config[OutputJsonKeys::Type] | "";
    if (type != expectedType)
    {
        return std::unexpected(
            MsgBus::MessageDispatchError::failed(0, std::string(OutputErrorCode::BuilderNotFound),
                                                 "No native strip descriptor matches the configured type"));
    }

    NativePrintStripConfig parsed;
    parsed.key = config[OutputJsonKeys::Key] | "";
    parsed.length = config[OutputJsonKeys::Length] | 1U;

    if (parsed.key.empty())
    {
        return std::unexpected(MsgBus::MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                                    "Output key must not be empty"));
    }

    if (parsed.length == 0)
    {
        return std::unexpected(MsgBus::MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                                    "Strip outputs require length > 0"));
    }

    return parsed;
}

[[nodiscard]] inline lw::protocols::Ws2812xProtocolSettings makeWs2812xSettings()
{
    lw::protocols::Ws2812xProtocolSettings settings{};
    settings.channelOrder = NativePrintChannelOrder;
    settings.idleHigh = false;
    return settings;
}

template <typename TProtocol>
[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<Color>>
makeNativePrintStripBus(const NativePrintStripConfig& config, typename TProtocol::SettingsType settings)
{
    const auto normalizedProtocolSettings = normalizeProtocolSettings<TProtocol>(std::move(settings));
    auto transport = std::make_unique<NativeConsoleTransport>(config.key);
    auto protocol = makeProtocol<TProtocol>(config.length, normalizedProtocolSettings, *transport);
    auto bus =
        std::make_unique<lw::busses::ReferenceBus<Color>>(config.length, std::move(protocol), std::move(transport));
    bus->begin();
    return bus;
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<Color>> buildPrintStripOutput(const NativePrintStripConfig& config)
{
    return makeNativePrintStripBus<OneWireRgbcwProtocol>(config, makeWs2812xSettings());
}

inline constexpr std::array<OutputTypePropertyMetadata, 3> NativePrintStripProperties = {{
    {"id", OutputTypePropertyKind::String, true, "Output ID", "Unique key used to identify this output configuration."},
    {"tp",
     OutputTypePropertyKind::String,
     true,
     "Output Type",
     "Registered output type identifier for this configuration.",
     std::nullopt,
     std::nullopt,
     {},
     "print"},
    {"len", OutputTypePropertyKind::Integer, true, "Strip Length", "Number of addressable pixels on this output.", 1},
}};

class NativePrintOutputTypeDescriptor final : public OutputTypeDescriptor
{
  public:
    NativePrintOutputTypeDescriptor()
        : OutputTypeDescriptor(
              OutputTypeMetadata{"print",
                                 "Native console print strip output",
                                 std::span<const OutputTypePropertyMetadata>{NativePrintStripProperties},
                                 {}})
    {
    }

    [[nodiscard]] bool matches(JsonObjectConst config) const override
    {
        return (config[MsgBus::Rendering::Detail::OutputJsonKeys::Type] | "") == type();
    }

    std::unique_ptr<lw::IPixelBus<Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseNativePrintStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildPrintStripOutput(*parsed);
    }

    [[nodiscard]] std::optional<MsgBus::MessageDispatchError> validate(JsonObjectConst config) const override
    {
        const auto parsed = parseNativePrintStripConfig(config, type());
        if (!parsed.has_value())
        {
            return parsed.error();
        }

        return std::nullopt;
    }
};

} // namespace Detail

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeNativeOutputTypeDescriptors()
{
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors;
    descriptors.push_back(std::make_unique<Detail::NativePrintOutputTypeDescriptor>());
    return descriptors;
}

} // namespace NativeOutputTypeDescriptors

} // namespace PicoLED
