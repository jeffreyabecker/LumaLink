#pragma once

#include <algorithm>
#include <array>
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

struct BuiltinStripConfig : OutputDefinitionVariant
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

[[nodiscard]] inline lw::protocols::Ws2812xProtocolSettings makeWs2812xSettings(const BuiltinStripConfig& config)
{
    lw::protocols::Ws2812xProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    settings.timing = toLumaWireTiming(config.timing);
    settings.idleHigh = config.idleHigh;
    return settings;
}

template <typename TProtocol>
[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>> makeStripBus(const BuiltinStripConfig& config,
                                                                            typename TProtocol::SettingsType settings)
{
    const auto normalizedProtocolSettings = normalizeProtocolSettings<TProtocol>(std::move(settings));
    const auto normalizedTransportSettings = normalizeTransportSettings<TProtocol>(
        makeStripTransportSettings(config), config.length, normalizedProtocolSettings);
    auto transport = std::make_unique<BuiltinStripTransport>(normalizedTransportSettings);
    auto protocol = makeProtocol<TProtocol>(config.length, normalizedProtocolSettings, *transport);
    auto bus =
        std::make_unique<lw::busses::ReferenceBus<lw::Color>>(config.length, std::move(protocol), std::move(transport));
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

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>> buildTm1814StripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Tm1814ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    settings.timing = toLumaWireTiming(config.timing);
    return makeStripBus<lw::protocols::Tm1814ProtocolT<lw::Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>> buildDotStarStripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Apa102ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    return makeStripBus<lw::protocols::Apa102Protocol<lw::Color, lw::Rgb8Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>> buildLpd8806StripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Lpd8806ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    return makeStripBus<lw::protocols::Lpd8806ProtocolT<lw::Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>> buildLpd6803StripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Lpd6803ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    return makeStripBus<lw::protocols::Lpd6803ProtocolT<lw::Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>> buildWs2801StripOutput(const BuiltinStripConfig& config)
{
    lw::protocols::Ws2801ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(config);
    return makeStripBus<lw::protocols::Ws2801ProtocolT<lw::Color, lw::Rgb8Color>>(config, settings);
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>> buildP9813StripOutput(const BuiltinStripConfig& config)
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
}

} // namespace Detail

} // namespace ArduinoOutputTypeDescriptors

} // namespace lumalink

namespace lumalink::json::traits
{

template <> struct object_fields<lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig>
{
    static constexpr auto members =
        std::make_tuple(&lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::type,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::key,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::length,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::invertedOutput,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::colorOrder,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::protocolColorModel,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::timing,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::idleHigh,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::pins,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::pioUnit,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig::frequencyKHz);
};

template <> struct object_fields<lumalink::ArduinoOutputTypeDescriptors::Detail::PwmLightConfig>
{
    static constexpr auto members =
        std::make_tuple(&lumalink::ArduinoOutputTypeDescriptors::Detail::PwmLightConfig::driver,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::PwmLightConfig::key,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::PwmLightConfig::pins);
};

} // namespace lumalink::json::traits