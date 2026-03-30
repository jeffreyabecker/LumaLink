#include "modules/platform_arduino/firmware/ArduinoModule.h"
#include "platform/HttpServerAdvancedCompat.h"

#include <httpadv/v1/platform/arduino/ArduinoWiFiTransport.h>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

#include "buses/PixelBus.h"
#include "buses/ReferenceBus.h"
#include "buses/ReferenceLightBus.h"
#include "colors/Color.h"
#include "protocols/DotStarProtocol.h"
#include "protocols/Lpd6803Protocol.h"
#include "protocols/Lpd8806Protocol.h"
#include "protocols/P9813Protocol.h"
#include "protocols/Tm1814Protocol.h"
#include "protocols/Ws2801Protocol.h"
#include "protocols/Ws2812xProtocol.h"
#include "render/OutputFactory.h"
#include "transports/Transports.h"

namespace PicoLED
{

namespace
{

// File-local output builder helpers.

using BuiltinStripTransport = lw::busses::PlatformDefaultTransport;
using BuiltinStripTransportSettings = lw::busses::PlatformDefaultTransportSettings;
using BuiltinLightDriver = lw::transports::PlatformDefaultLightDriver<Color>;
using BuiltinLightDriverSettings = typename BuiltinLightDriver::LightDriverSettingsType;

using OneWireRgbProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgb8Color>;
using OneWireRgbwProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgbw8Color>;
using OneWireRgbcwProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgbcw8Color>;
constexpr std::array<char, 5> LightChannels = {'R', 'G', 'B', 'W', 'C'};
constexpr std::array<const char*, 6> RgbOrders = {"GRB", "RGB", "BRG", "RBG", "BGR", "GBR"};
constexpr std::array<const char*, 7> RgbwOrders = {"GRBW", "RGBW", "BRGW", "RBGW", "BGRW", "GBRW", "WRGB"};
constexpr std::array<const char*, 3> RgbcwOrders = {"RGBCW", "GRBCW", "BGRCW"};

[[nodiscard]] const char* stableOrderCString(const std::string_view order,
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

[[nodiscard]] const char* stableColorOrderCString(const OutputDescriptor& descriptor)
{
    if (descriptor.protocolColorModel == "rgb")
    {
        return stableOrderCString(descriptor.colorOrder,
                                  std::span<const char* const>{RgbOrders.data(), RgbOrders.size()});
    }

    if (descriptor.protocolColorModel == "rgbw")
    {
        return stableOrderCString(descriptor.colorOrder,
                                  std::span<const char* const>{RgbwOrders.data(), RgbwOrders.size()});
    }

    if (descriptor.protocolColorModel == "rgbcw")
    {
        return stableOrderCString(descriptor.colorOrder,
                                  std::span<const char* const>{RgbcwOrders.data(), RgbcwOrders.size()});
    }

    return nullptr;
}

template <typename TProtocol>
[[nodiscard]] typename TProtocol::SettingsType normalizeProtocolSettings(typename TProtocol::SettingsType settings)
{
    using SettingsType = typename TProtocol::SettingsType;

    if constexpr (requires(SettingsType value) { SettingsType::template normalizeForColor<Color>(value); })
    {
        return SettingsType::template normalizeForColor<Color>(std::move(settings));
    }

    return settings;
}

template <typename TProtocol, typename TTransportSettings>
[[nodiscard]] TTransportSettings normalizeTransportSettings(TTransportSettings settings, const uint32_t pixelCount,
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
[[nodiscard]] std::unique_ptr<lw::protocols::IProtocol<Color>>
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

[[nodiscard]] BuiltinLightDriverSettings normalizeLightDriverSettings(BuiltinLightDriverSettings settings)
{
    if constexpr (requires(BuiltinLightDriverSettings value) { BuiltinLightDriverSettings::normalize(value); })
    {
        return BuiltinLightDriverSettings::normalize(std::move(settings));
    }

    return settings;
}

[[nodiscard]] lw::transports::OneWireTiming toLumaWireTiming(const OneWireTimingConfig& timing)
{
    return lw::transports::OneWireTiming{
        timing.t0hNs,
        timing.t0lNs,
        timing.t1hNs,
        timing.t1lNs,
        timing.resetNs,
        timing.cadence == OneWireCadence::FourStep ? lw::transports::EncodedClockDataBitPattern::FourStep
                                                   : lw::transports::EncodedClockDataBitPattern::ThreeStep,
    };
}

[[nodiscard]] BuiltinStripTransportSettings makeStripTransportSettings(const OutputDescriptor& descriptor)
{
    BuiltinStripTransportSettings settings{};

#if defined(ARDUINO_ARCH_RP2040)
    settings.dataPin = descriptor.pins.empty() ? -1 : descriptor.pins.front();
    settings.clockPin = descriptor.pins.size() == 2 ? descriptor.pins[1] : -1;
    settings.invert = descriptor.invertedOutput;
    settings.pioIndex = descriptor.pioUnit;
    if (descriptor.frequencyKHz.has_value())
    {
        settings.clockRateHz = *descriptor.frequencyKHz * 1000U;
    }
#else
    (void)descriptor;
#endif

    return settings;
}

[[nodiscard]] lw::protocols::Ws2812xProtocolSettings makeWs2812xSettings(const OutputDescriptor& descriptor)
{
    lw::protocols::Ws2812xProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(descriptor);
    settings.timing = toLumaWireTiming(descriptor.timing);
    settings.idleHigh = descriptor.idleHigh;
    return settings;
}

template <typename TProtocol>
[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> makeStripBus(const OutputDescriptor& descriptor,
                                                                 typename TProtocol::SettingsType settings)
{
    const auto normalizedProtocolSettings = normalizeProtocolSettings<TProtocol>(std::move(settings));
    const auto normalizedTransportSettings = normalizeTransportSettings<TProtocol>(
        makeStripTransportSettings(descriptor), descriptor.length, normalizedProtocolSettings);
    auto transport = std::make_unique<BuiltinStripTransport>(normalizedTransportSettings);
    auto protocol = makeProtocol<TProtocol>(descriptor.length, normalizedProtocolSettings, *transport);
    auto bus =
        std::make_unique<lw::busses::ReferenceBus<Color>>(descriptor.length, std::move(protocol), std::move(transport));
    bus->begin();
    return bus;
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildBuiltinOneWireStripOutput(const OutputDescriptor& descriptor)
{
    const auto settings = makeWs2812xSettings(descriptor);

    if (descriptor.protocolColorModel == "rgb")
    {
        return makeStripBus<OneWireRgbProtocol>(descriptor, settings);
    }

    if (descriptor.protocolColorModel == "rgbw")
    {
        return makeStripBus<OneWireRgbwProtocol>(descriptor, settings);
    }

    if (descriptor.protocolColorModel == "rgbcw")
    {
        return makeStripBus<OneWireRgbcwProtocol>(descriptor, settings);
    }

    return nullptr;
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildTm1814StripOutput(const OutputDescriptor& descriptor)
{
    lw::protocols::Tm1814ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(descriptor);
    settings.timing = toLumaWireTiming(descriptor.timing);
    return makeStripBus<lw::protocols::Tm1814ProtocolT<Color>>(descriptor, settings);
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildDotStarStripOutput(const OutputDescriptor& descriptor)
{
    lw::protocols::Apa102ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(descriptor);
    return makeStripBus<lw::protocols::Apa102Protocol<Color, lw::Rgb8Color>>(descriptor, settings);
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildLpd8806StripOutput(const OutputDescriptor& descriptor)
{
    lw::protocols::Lpd8806ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(descriptor);
    return makeStripBus<lw::protocols::Lpd8806ProtocolT<Color>>(descriptor, settings);
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildLpd6803StripOutput(const OutputDescriptor& descriptor)
{
    lw::protocols::Lpd6803ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(descriptor);
    return makeStripBus<lw::protocols::Lpd6803ProtocolT<Color>>(descriptor, settings);
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildWs2801StripOutput(const OutputDescriptor& descriptor)
{
    lw::protocols::Ws2801ProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(descriptor);
    return makeStripBus<lw::protocols::Ws2801ProtocolT<Color, lw::Rgb8Color>>(descriptor, settings);
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildP9813StripOutput(const OutputDescriptor& descriptor)
{
    lw::protocols::P9813ProtocolSettings settings{};
    return makeStripBus<lw::protocols::P9813ProtocolT<Color>>(descriptor, settings);
}

[[nodiscard]] BuiltinLightDriverSettings makeLightDriverSettings(const OutputDescriptor& descriptor)
{
    BuiltinLightDriverSettings settings{};

#if defined(ARDUINO_ARCH_RP2040)
    settings.pins['R'] = -1;
    settings.pins['G'] = -1;
    settings.pins['B'] = -1;
    settings.pins['W'] = -1;
    settings.pins['C'] = -1;

    for (const char channel : LightChannels)
    {
        const auto pinIterator = descriptor.channelPins.find(channel);
        settings.pins[channel] =
            pinIterator != descriptor.channelPins.end() ? static_cast<int>(pinIterator->second) : -1;
    }
#else
    (void)descriptor;
#endif

    return settings;
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildPwmLightOutput(const OutputDescriptor& descriptor)
{
    auto driver =
        std::make_unique<BuiltinLightDriver>(normalizeLightDriverSettings(makeLightDriverSettings(descriptor)));
    auto bus = std::make_unique<lw::busses::ReferenceLightBus<Color>>(std::move(driver));
    bus->begin();
    return bus;
}

[[nodiscard]] bool registerArduinoOutputBuilders(OutputFactory& outputFactory)
{
    bool succeeded = true;
    succeeded = outputFactory.registerBuilder("Ws2812x", buildBuiltinOneWireStripOutput) && succeeded;
    succeeded = outputFactory.registerBuilder("Tm1829", buildBuiltinOneWireStripOutput) && succeeded;
    succeeded = outputFactory.registerBuilder("Tm1814", buildTm1814StripOutput) && succeeded;
    succeeded = outputFactory.registerBuilder("DotStar", buildDotStarStripOutput) && succeeded;
    succeeded = outputFactory.registerBuilder("Lpd8806", buildLpd8806StripOutput) && succeeded;
    succeeded = outputFactory.registerBuilder("Lpd6803", buildLpd6803StripOutput) && succeeded;
    succeeded = outputFactory.registerBuilder("Ws2801", buildWs2801StripOutput) && succeeded;
    succeeded = outputFactory.registerBuilder("P9813", buildP9813StripOutput) && succeeded;
    succeeded = outputFactory.registerBuilder("pwm", buildPwmLightOutput) && succeeded;
    return succeeded;
}
} // namespace

// ArduinoModule lifecycle.
ArduinoModule::ArduinoModule() : Module(ModuleName, StartupRequiredRank, true)
{
}

bool ArduinoModule::initialize(ServiceRegistry& services)
{
    if (registered_)
    {
        services.set(ServiceRegistry::HttpTransportFactoryServiceTag, transportFactory_.get());
        return true;
    }

    OutputFactory* outputFactory = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    if (outputFactory == nullptr)
    {
        return false;
    }

    transportFactory_ = HttpServerAdvanced::createArduinoWiFiTransportFactory();
    if (transportFactory_ == nullptr)
    {
        return false;
    }

    services.set(ServiceRegistry::HttpTransportFactoryServiceTag, transportFactory_.get());

    registered_ = registerArduinoOutputBuilders(*outputFactory);

    return registered_;
}

bool ArduinoModule::configure(ServiceRegistry& services)
{
    if (transportFactory_ != nullptr)
    {
        services.set(ServiceRegistry::HttpTransportFactoryServiceTag, transportFactory_.get());
    }

    return registered_;
}

} // namespace PicoLED
