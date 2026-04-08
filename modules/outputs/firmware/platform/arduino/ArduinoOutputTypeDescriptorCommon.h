#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <expected>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "buses/PixelBus.h"
#include "buses/ReferenceBus.h"
#include "buses/ReferenceLightBus.h"
#include "colors/Color.h"
#include "module/OutputTypeDescriptor.h"
#include "protocols/DotStarProtocol.h"
#include "protocols/Lpd6803Protocol.h"
#include "protocols/Lpd8806Protocol.h"
#include "protocols/P9813Protocol.h"
#include "protocols/Tm1814Protocol.h"
#include "protocols/Ws2801Protocol.h"
#include "protocols/Ws2812xProtocol.h"
#include "render/RenderingJsonSupport.h"
#include "transports/Transports.h"

namespace lumalink
{

namespace ArduinoOutputTypeDescriptors
{

namespace Detail
{

using BuiltinStripTransport = lw::busses::PlatformDefaultTransport;
using BuiltinStripTransportSettings = lw::busses::PlatformDefaultTransportSettings;
using BuiltinLightDriver = lw::transports::PlatformDefaultLightDriver<lw::Color>;
using BuiltinLightDriverSettings = typename BuiltinLightDriver::LightDriverSettingsType;

using OneWireRgbProtocol = lw::protocols::Ws2812xProtocol<lw::Color, lw::Rgb8Color>;
using OneWireRgbwProtocol = lw::protocols::Ws2812xProtocol<lw::Color, lw::Rgbw8Color>;
using OneWireRgbcwProtocol = lw::protocols::Ws2812xProtocol<lw::Color, lw::Rgbcw8Color>;

inline constexpr std::array<char, 5> LightChannels = {'R', 'G', 'B', 'W', 'C'};
inline constexpr std::array<const char*, 6> RgbOrders = {"GRB", "RGB", "BRG", "RBG", "BGR", "GBR"};
inline constexpr std::array<const char*, 7> RgbwOrders = {"GRBW", "RGBW", "BRGW", "RBGW", "BGRW", "GBRW", "WRGB"};
inline constexpr std::array<const char*, 3> RgbcwOrders = {"RGBCW", "GRBCW", "BGRCW"};

struct StripTimingSettings
{
    uint32_t t0hNs = 400;
    uint32_t t0lNs = 850;
    uint32_t t1hNs = 800;
    uint32_t t1lNs = 450;
    uint32_t resetNs = 50000;
    uint8_t cadence = 3;

    [[nodiscard]] bool operator==(const StripTimingSettings& other) const = default;
};

struct BuiltinStripConfig
{
    std::string type;
    std::string key;
    uint32_t length = 1;
    bool invertedOutput = false;
    std::string colorOrder = "GRB";
    std::string protocolColorModel = "rgb";
    StripTimingSettings timing{};
    bool idleHigh = false;
    std::vector<uint8_t> pins{};
    uint8_t pioUnit = 0;
    std::optional<uint32_t> frequencyKHz = std::nullopt;

    [[nodiscard]] bool operator==(const BuiltinStripConfig& other) const = default;
};

struct PwmLightConfig
{
    std::string driver = "pwm";
    std::string key;
    std::array<int, 5> pins = {-1, -1, -1, -1, -1};

    [[nodiscard]] bool operator==(const PwmLightConfig& other) const = default;
};

[[nodiscard]] inline const char* stableOrderCString(const std::string_view order,
                                                    const std::span<const char* const> validOrders)
{
    for (const char* candidate : validOrders)
    {
        if (order == candidate)
        {
            return candidate;
        }
    }

    return nullptr;
}

[[nodiscard]] inline const char* stableColorOrderCString(const BuiltinStripConfig& config)
{
    if (config.protocolColorModel == "rgb")
    {
        return stableOrderCString(config.colorOrder, std::span<const char* const>{RgbOrders.data(), RgbOrders.size()});
    }

    if (config.protocolColorModel == "rgbw")
    {
        return stableOrderCString(config.colorOrder,
                                  std::span<const char* const>{RgbwOrders.data(), RgbwOrders.size()});
    }

    if (config.protocolColorModel == "rgbcw")
    {
        return stableOrderCString(config.colorOrder,
                                  std::span<const char* const>{RgbcwOrders.data(), RgbcwOrders.size()});
    }

    return nullptr;
}

template <typename TProtocol>
[[nodiscard]] inline typename TProtocol::SettingsType
normalizeProtocolSettings(typename TProtocol::SettingsType settings)
{
    using SettingsType = typename TProtocol::SettingsType;

    if constexpr (requires(SettingsType value) { SettingsType::template normalizeForColor<lw::Color>(value); })
    {
        return SettingsType::template normalizeForColor<lw::Color>(std::move(settings));
    }

    return settings;
}

template <typename TProtocol, typename TTransportSettings>
[[nodiscard]] inline TTransportSettings
normalizeTransportSettings(TTransportSettings settings, const uint32_t pixelCount,
                           const typename TProtocol::SettingsType& protocolSettings)
{
    using SettingsType = typename TProtocol::SettingsType;
    const lw::PixelCount protocolPixelCount =
        static_cast<lw::PixelCount>(std::min<uint32_t>(pixelCount, std::numeric_limits<lw::PixelCount>::max()));

    if constexpr (requires(const SettingsType& protocol, TTransportSettings& transport) {
                      TProtocol::normalizeTransportSettings(protocolPixelCount, protocol, transport);
                  })
    {
        TProtocol::normalizeTransportSettings(protocolPixelCount, protocolSettings, settings);
    }

    if constexpr (requires(const SettingsType& protocol, TTransportSettings& transport) {
                      SettingsType::applyTransportDefaults(protocol, transport);
                  })
    {
        SettingsType::applyTransportDefaults(protocolSettings, settings);
    }

    return settings;
}

template <typename TProtocol, typename TTransport>
[[nodiscard]] inline std::unique_ptr<lw::protocols::IProtocol<lw::Color>>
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

[[nodiscard]] inline BuiltinLightDriverSettings normalizeLightDriverSettings(BuiltinLightDriverSettings settings)
{
    if constexpr (requires(BuiltinLightDriverSettings value) { BuiltinLightDriverSettings::normalize(value); })
    {
        return BuiltinLightDriverSettings::normalize(std::move(settings));
    }

    return settings;
}

[[nodiscard]] inline std::expected<BuiltinStripConfig, MessageDispatchError>
parseStripConfig(JsonObjectConst config, const std::string_view expectedType)
{
    using namespace lumalink::rendering_json::Detail;

    const std::string_view type = config[OutputJsonKeys::Type] | "";
    if (type != expectedType)
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::BuilderNotFound),
                                                            "No Arduino strip descriptor matches the configured type"));
    }

    BuiltinStripConfig parsed;
    parsed.type = std::string(type);
    parsed.key = config[OutputJsonKeys::Key] | "";
    parsed.length = config[OutputJsonKeys::Length] | 1U;
    parsed.invertedOutput = config[OutputJsonKeys::InvertedOutput] | false;
    parsed.colorOrder = config[OutputJsonKeys::ColorOrder] | "GRB";
    parsed.protocolColorModel = config[OutputJsonKeys::ProtocolColorModel] | "rgb";
    parsed.idleHigh = config[OutputJsonKeys::IdleHigh] | false;
    parsed.pioUnit = static_cast<uint8_t>(config[OutputJsonKeys::PioUnit] | 0);

    const JsonObjectConst timing = config[OutputJsonKeys::Timing].as<JsonObjectConst>();
    if (!timing.isNull())
    {
        parsed.timing.t0hNs = timing[OutputJsonKeys::T0hNs] | parsed.timing.t0hNs;
        parsed.timing.t0lNs = timing[OutputJsonKeys::T0lNs] | parsed.timing.t0lNs;
        parsed.timing.t1hNs = timing[OutputJsonKeys::T1hNs] | parsed.timing.t1hNs;
        parsed.timing.t1lNs = timing[OutputJsonKeys::T1lNs] | parsed.timing.t1lNs;
        parsed.timing.resetNs = timing[OutputJsonKeys::ResetNs] | parsed.timing.resetNs;
        parsed.timing.cadence = static_cast<uint8_t>(timing[OutputJsonKeys::Cadence] | parsed.timing.cadence);
    }

    if (!config[OutputJsonKeys::Pin].isNull())
    {
        parsed.pins.push_back(static_cast<uint8_t>(config[OutputJsonKeys::Pin].as<uint32_t>()));
    }

    const JsonArrayConst pins = config[OutputJsonKeys::Pins].as<JsonArrayConst>();
    if (!pins.isNull())
    {
        for (JsonVariantConst pin : pins)
        {
            parsed.pins.push_back(static_cast<uint8_t>(pin.as<uint32_t>()));
        }
    }

    if (!config[OutputJsonKeys::FrequencyKHz].isNull())
    {
        parsed.frequencyKHz = config[OutputJsonKeys::FrequencyKHz].as<uint32_t>();
    }

    if (parsed.key.empty())
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                            "Output key must not be empty"));
    }

    if (parsed.length == 0)
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                            "Strip outputs require length > 0"));
    }

    return parsed;
}

[[nodiscard]] inline std::expected<PwmLightConfig, MessageDispatchError>
parsePwmLightConfig(JsonObjectConst config, const std::string_view expectedDriver)
{
    using namespace lumalink::rendering_json::Detail;

    const std::string_view driver = config[OutputJsonKeys::Driver] | "";
    if (driver != expectedDriver)
    {
        return std::unexpected(
            MessageDispatchError::failed(0, std::string(OutputErrorCode::BuilderNotFound),
                                         "No Arduino light descriptor matches the configured driver"));
    }

    PwmLightConfig parsed;
    parsed.driver = std::string(driver);
    parsed.key = config[OutputJsonKeys::Key] | "";
    if (parsed.key.empty())
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                            "Output key must not be empty"));
    }

    const JsonObjectConst channelPins = config[OutputJsonKeys::ChannelPins].as<JsonObjectConst>();
    bool foundChannel = false;
    if (!channelPins.isNull())
    {
        for (JsonPairConst entry : channelPins)
        {
            const char* key = entry.key().c_str();
            if (key == nullptr || key[0] == '\0' || entry.value().isNull())
            {
                continue;
            }

            const char normalized = static_cast<char>(std::toupper(static_cast<unsigned char>(key[0])));
            for (std::size_t index = 0; index < LightChannels.size(); ++index)
            {
                if (LightChannels[index] == normalized)
                {
                    parsed.pins[index] = static_cast<int>(entry.value().as<uint32_t>());
                    foundChannel = true;
                    break;
                }
            }
        }
    }

    if (!foundChannel)
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                            "Light output requires at least one mapped channel pin"));
    }

    return parsed;
}

[[nodiscard]] inline lw::transports::OneWireTiming toLumaWireTiming(const StripTimingSettings& timing)
{
    return lw::transports::OneWireTiming{
        timing.t0hNs,
        timing.t0lNs,
        timing.t1hNs,
        timing.t1lNs,
        timing.resetNs,
        timing.cadence == 4 ? lw::transports::EncodedClockDataBitPattern::FourStep
                            : lw::transports::EncodedClockDataBitPattern::ThreeStep,
    };
}

[[nodiscard]] inline BuiltinStripTransportSettings makeStripTransportSettings(const BuiltinStripConfig& config)
{
    BuiltinStripTransportSettings settings{};

#if defined(ARDUINO_ARCH_RP2040)
    settings.dataPin = config.pins.empty() ? -1 : config.pins.front();
    settings.clockPin = config.pins.size() == 2 ? config.pins[1] : -1;
    settings.invert = config.invertedOutput;
    settings.pioIndex = config.pioUnit;
    if (config.frequencyKHz.has_value())
    {
        settings.clockRateHz = *config.frequencyKHz * 1000U;
    }
#else
    (void)config;
#endif

    return settings;
}

[[nodiscard]] inline lw::protocols::Ws2812xProtocolSettings makeWs2812xSettings(const BuiltinStripConfig& config)
{
    lw::protocols::Ws2812xProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    settings.timing = toLumaWireTiming(config.timing);
    settings.idleHigh = config.idleHigh;
    return settings;
}

template <typename TProtocol>
[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>>
makeStripBus(const BuiltinStripConfig& config, typename TProtocol::SettingsType settings)
{
    const auto normalizedProtocolSettings = normalizeProtocolSettings<TProtocol>(std::move(settings));
    const auto normalizedTransportSettings = normalizeTransportSettings<TProtocol>(
        makeStripTransportSettings(config), config.length, normalizedProtocolSettings);
    auto transport = std::make_unique<BuiltinStripTransport>(normalizedTransportSettings);
    auto protocol = makeProtocol<TProtocol>(config.length, normalizedProtocolSettings, *transport);
    auto bus =
        std::make_unique<lw::busses::ReferenceBus<lw::Color>>(config.length, std::move(protocol),
                                      std::move(transport));
    bus->begin();
    return bus;
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>>
buildBuiltinOneWireStripOutput(const BuiltinStripConfig& config)
{
    const auto settings = makeWs2812xSettings(config);

    if (config.protocolColorModel == "rgb")
    {
        return makeStripBus<OneWireRgbProtocol>(config, settings);
    }

    if (config.protocolColorModel == "rgbw")
    {
        return makeStripBus<OneWireRgbwProtocol>(config, settings);
    }

    return makeStripBus<OneWireRgbcwProtocol>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>>
buildTm1814StripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Tm1814ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    settings.timing = toLumaWireTiming(config.timing);
    return makeStripBus<lw::protocols::Tm1814ProtocolT<lw::Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>>
buildDotStarStripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Apa102ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    return makeStripBus<lw::protocols::Apa102Protocol<lw::Color, lw::Rgb8Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>>
buildLpd8806StripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Lpd8806ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    return makeStripBus<lw::protocols::Lpd8806ProtocolT<lw::Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>>
buildLpd6803StripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Lpd6803ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    return makeStripBus<lw::protocols::Lpd6803ProtocolT<lw::Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>>
buildWs2801StripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Ws2801ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    return makeStripBus<lw::protocols::Ws2801ProtocolT<lw::Color, lw::Rgb8Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>>
buildP9813StripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::P9813ProtocolSettings settings{};
    return makeStripBus<lw::protocols::P9813ProtocolT<lw::Color>>(config, settings);
}

[[nodiscard]] inline BuiltinLightDriverSettings makeLightDriverSettings(const PwmLightConfig& config)
{
    BuiltinLightDriverSettings settings{};

#if defined(ARDUINO_ARCH_RP2040)
    settings.pins['R'] = config.pins[0];
    settings.pins['G'] = config.pins[1];
    settings.pins['B'] = config.pins[2];
    settings.pins['W'] = config.pins[3];
    settings.pins['C'] = config.pins[4];
#else
    (void)config;
#endif

    return settings;
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>> buildPwmLightOutput(const PwmLightConfig& config)
{
    auto driver = std::make_unique<BuiltinLightDriver>(normalizeLightDriverSettings(makeLightDriverSettings(config)));
    auto bus = std::make_unique<lw::busses::ReferenceLightBus<lw::Color>>(std::move(driver));
    bus->begin();
    return bus;
}

} // namespace Detail

} // namespace ArduinoOutputTypeDescriptors

} // namespace lumalink