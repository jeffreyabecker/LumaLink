#include "output/OutputFactory.h"

#include <algorithm>
#include <array>
#include <limits>
#include <type_traits>
#include <utility>

#include "buses/AggregateBus.h"
#include "buses/PixelBus.h"
#include "buses/ReferenceBus.h"
#include "buses/ReferenceLightBus.h"
#include "colors/Color.h"
#include "core/IPixelBus.h"
#include "protocols/DotStarProtocol.h"
#include "protocols/Lpd6803Protocol.h"
#include "protocols/Lpd8806Protocol.h"
#include "protocols/P9813Protocol.h"
#include "protocols/Tm1814Protocol.h"
#include "protocols/Ws2801Protocol.h"
#include "protocols/Ws2812xProtocol.h"
#include "transports/Transports.h"

namespace PicoLED
{

using BuiltinStripTransport = lw::busses::PlatformDefaultTransport;
using BuiltinStripTransportSettings = lw::busses::PlatformDefaultTransportSettings;
using BuiltinLightDriver = lw::transports::PlatformDefaultLightDriver<OutputSurfaceColor>;
using BuiltinLightDriverSettings = typename BuiltinLightDriver::LightDriverSettingsType;

class OutputRuntime
{
  public:
    explicit OutputRuntime(std::unique_ptr<lw::IPixelBus<OutputSurfaceColor>> bus) : bus_(std::move(bus)) {}

    [[nodiscard]] bool isAddressable() const { return bus_ != nullptr; }

    [[nodiscard]] uint32_t addressableLength() const { return bus_ == nullptr ? 0U : bus_->pixels().size(); }

    [[nodiscard]] lw::IPixelBus<OutputSurfaceColor>* bus() { return bus_.get(); }
    [[nodiscard]] const lw::IPixelBus<OutputSurfaceColor>* bus() const { return bus_.get(); }

  private:
    std::unique_ptr<lw::IPixelBus<OutputSurfaceColor>> bus_;
};

namespace
{

using OneWireRgbProtocol = lw::protocols::Ws2812xProtocol<OutputSurfaceColor, lw::Rgb8Color>;
using OneWireRgbwProtocol = lw::protocols::Ws2812xProtocol<OutputSurfaceColor, lw::Rgbw8Color>;
using OneWireRgbcwProtocol = lw::protocols::Ws2812xProtocol<OutputSurfaceColor, lw::Rgbcw8Color>;
constexpr std::array<const char*, 6> RgbOrders = {"GRB", "RGB", "BRG", "RBG", "BGR", "GBR"};
constexpr std::array<const char*, 7> RgbwOrders = {"GRBW", "RGBW", "BRGW", "RBGW", "BGRW", "GBRW", "WRGB"};
constexpr std::array<const char*, 3> RgbcwOrders = {"RGBCW", "GRBCW", "BGRCW"};

template <typename TSettings, typename = void> struct SettingsHasNormalizeForColor : std::false_type
{
};

template <typename TSettings>
struct SettingsHasNormalizeForColor<
    TSettings,
    std::void_t<decltype(TSettings::template normalizeForColor<OutputSurfaceColor>(std::declval<TSettings>()))>>
    : std::true_type
{
};

template <typename TSettings, typename = void> struct SettingsHasNormalize : std::false_type
{
};

template <typename TSettings>
struct SettingsHasNormalize<TSettings, std::void_t<decltype(TSettings::normalize(std::declval<TSettings>()))>>
    : std::true_type
{
};

template <typename TSettings, typename = void> struct SettingsHasNormalizePixelCount : std::false_type
{
};

template <typename TSettings>
struct SettingsHasNormalizePixelCount<
    TSettings, std::void_t<decltype(TSettings::normalize(std::declval<TSettings>(), std::declval<lw::PixelCount>()))>>
    : std::true_type
{
};

template <typename TProtocolSettings, typename TTransportSettings, typename = void>
struct ProtocolSettingsHasApplyTransportDefaults : std::false_type
{
};

template <typename TProtocolSettings, typename TTransportSettings>
struct ProtocolSettingsHasApplyTransportDefaults<
    TProtocolSettings, TTransportSettings,
    std::void_t<decltype(TProtocolSettings::applyTransportDefaults(
        std::declval<const TProtocolSettings&>(), std::declval<TTransportSettings&>()))>> : std::true_type
{
};

template <typename TProtocol, typename TProtocolSettings, typename TTransportSettings, typename = void>
struct ProtocolHasNormalizeTransportSettings : std::false_type
{
};

template <typename TProtocol, typename TProtocolSettings, typename TTransportSettings>
struct ProtocolHasNormalizeTransportSettings<
    TProtocol, TProtocolSettings, TTransportSettings,
    std::void_t<decltype(TProtocol::normalizeTransportSettings(std::declval<lw::PixelCount>(),
                                                               std::declval<const TProtocolSettings&>(),
                                                               std::declval<TTransportSettings&>()))>> : std::true_type
{
};

[[nodiscard]] bool stringEquals(std::string_view left, std::string_view right)
{
    return left == right;
}

[[nodiscard]] bool isOneWireStripType(std::string_view type)
{
    return type == "Ws2812x" || type == "Tm1814" || type == "Tm1829" || type == "Ucs8903" || type == "Ucs8904";
}

[[nodiscard]] bool isClockedStripType(std::string_view type)
{
    return type == "DotStar" || type == "Lpd8806" || type == "Lpd6803" || type == "Ws2801" || type == "P9813";
}

[[nodiscard]] bool isBuiltinStripType(std::string_view type)
{
    return type == "Ws2812x" || type == "Tm1814" || type == "Tm1829" || type == "DotStar" || type == "Lpd8806" ||
           type == "Lpd6803" || type == "Ws2801" || type == "P9813";
}

[[nodiscard]] bool isValidOrder(std::string_view order, std::span<const char* const> validOrders)
{
    for (const char* candidate : validOrders)
    {
        if (order == candidate)
        {
            return true;
        }
    }

    return false;
}

[[nodiscard]] const char* stableOrderCString(std::string_view order, std::span<const char* const> validOrders)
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

    if constexpr (requires(SettingsType value) { SettingsType::template normalizeForColor<OutputSurfaceColor>(value); })
    {
        return SettingsType::template normalizeForColor<OutputSurfaceColor>(std::move(settings));
    }

    return settings;
}

template <typename TProtocol>
[[nodiscard]] BuiltinStripTransportSettings
normalizeStripTransportSettings(BuiltinStripTransportSettings settings, const uint32_t pixelCount,
                                const typename TProtocol::SettingsType& protocolSettings)
{
    using SettingsType = typename TProtocol::SettingsType;
    const lw::PixelCount protocolPixelCount =
        static_cast<lw::PixelCount>(std::min<uint32_t>(pixelCount, std::numeric_limits<lw::PixelCount>::max()));

    if constexpr (requires(const SettingsType& protocol, BuiltinStripTransportSettings& transport) {
                      TProtocol::normalizeTransportSettings(protocolPixelCount, protocol, transport);
                  })
    {
        TProtocol::normalizeTransportSettings(protocolPixelCount, protocolSettings, settings);
    }

    if constexpr (requires(const SettingsType& protocol, BuiltinStripTransportSettings& transport) {
                      SettingsType::applyTransportDefaults(protocol, transport);
                  })
    {
        SettingsType::applyTransportDefaults(protocolSettings, settings);
    }

    return settings;
}

template <typename TProtocol>
[[nodiscard]] std::unique_ptr<lw::protocols::IProtocol<OutputSurfaceColor>>
makeProtocol(const uint32_t pixelCount, typename TProtocol::SettingsType settings, BuiltinStripTransport& transport)
{
    const uint16_t protocolPixelCount =
        static_cast<uint16_t>(std::min<uint32_t>(pixelCount, std::numeric_limits<uint16_t>::max()));

    if constexpr (std::is_constructible_v<TProtocol, uint16_t, typename TProtocol::SettingsType>)
    {
        return std::make_unique<TProtocol>(protocolPixelCount, std::move(settings));
    }
    else
    {
        return std::make_unique<TProtocol>(protocolPixelCount, std::move(settings), transport);
    }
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

[[nodiscard]] bool isValidOneWireTiming(const OneWireTimingConfig& timing)
{
    const auto cadence = timing.cadence;
    return timing.t0hNs > 0 && timing.t0lNs > 0 && timing.t1hNs > 0 && timing.t1lNs > 0 && timing.resetNs > 0 &&
           (cadence == OneWireCadence::ThreeStep || cadence == OneWireCadence::FourStep);
}

[[nodiscard]] bool usesUnsupportedStripOptions(const OutputDescriptor& descriptor)
{
    return descriptor.reversed || descriptor.invertGamma || descriptor.gammaMethod != "none" ||
           descriptor.autoWhiteLevel != "none";
}

[[nodiscard]] lw::IPixelBus<OutputSurfaceColor>* outputBusOrNull(BuiltOutput& output)
{
    return output.output == nullptr ? nullptr : output.output->bus();
}

[[nodiscard]] const BuiltOutput* findDescriptorByKey(std::span<const BuiltOutput> outputs, std::string_view key)
{
    for (const BuiltOutput& output : outputs)
    {
        if (stringEquals(key, output.descriptor.key))
        {
            return &output;
        }
    }

    return nullptr;
}

[[nodiscard]] bool hasDuplicateMember(const std::vector<std::string>& members)
{
    for (std::size_t index = 0; index < members.size(); ++index)
    {
        for (std::size_t otherIndex = index + 1; otherIndex < members.size(); ++otherIndex)
        {
            if (stringEquals(members[index], members[otherIndex]))
            {
                return true;
            }
        }
    }

    return false;
}

void appendCommonDescriptorIssues(const OutputDescriptor& descriptor, OutputValidationResult& result)
{
    if (descriptor.key.empty())
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid, "Output key must not be empty");
    }
}

void validateStripDescriptor(const OutputDescriptor& descriptor, OutputValidationResult& result)
{
    if (descriptor.length == 0)
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid, "Strip outputs require length > 0");
    }

    if (descriptor.type.empty())
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid, "Strip outputs require a type");
        return;
    }

    if (isOneWireStripType(descriptor.type) && descriptor.pins.size() != 1)
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "One-wire strip outputs require exactly one data pin");
    }

    if (isOneWireStripType(descriptor.type) && !isValidOneWireTiming(descriptor.timing))
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "One-wire strip outputs require a fully specified valid timing object");
    }

    if (isClockedStripType(descriptor.type) && descriptor.pins.size() != 2)
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "Clocked strip outputs require exactly two pins [data, clock]");
    }

    if (usesUnsupportedStripOptions(descriptor))
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "Built-in strip outputs do not yet support reversed, gamma, or autoWhiteLevel options");
    }

    if (descriptor.protocolColorModel == "rgb")
    {
        if (!isValidOrder(descriptor.colorOrder, std::span<const char* const>{RgbOrders.data(), RgbOrders.size()}))
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "RGB strip outputs require a valid 3-channel color order");
        }
    }
    else if (descriptor.protocolColorModel == "rgbw")
    {
        if (!isValidOrder(descriptor.colorOrder, std::span<const char* const>{RgbwOrders.data(), RgbwOrders.size()}))
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "RGBW strip outputs require a valid 4-channel color order");
        }
    }
    else if (descriptor.protocolColorModel == "rgbcw")
    {
        if (!isValidOrder(descriptor.colorOrder, std::span<const char* const>{RgbcwOrders.data(), RgbcwOrders.size()}))
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "RGBCW strip outputs require a valid 5-channel color order");
        }
    }
    else
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "Unsupported protocolColorModel for strip output");
    }

    if (descriptor.type == "Tm1814")
    {
        if (descriptor.protocolColorModel != "rgbw" || descriptor.colorOrder != "WRGB" || !descriptor.idleHigh)
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "Tm1814 requires rgbw, WRGB, and idleHigh=true");
        }
    }

    if (descriptor.type == "Tm1829")
    {
        if (descriptor.protocolColorModel != "rgb" || !descriptor.idleHigh)
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "Tm1829 requires rgb and idleHigh=true");
        }
    }

    if (descriptor.type == "DotStar" || descriptor.type == "Lpd8806" || descriptor.type == "Lpd6803" ||
        descriptor.type == "Ws2801" || descriptor.type == "P9813")
    {
        if (descriptor.protocolColorModel != "rgb")
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "Clocked strip built-ins currently support rgb protocolColorModel only");
        }
    }

#if defined(ARDUINO_ARCH_RP2040) && !defined(NATIVE_BUILD)
    if (isClockedStripType(descriptor.type) && descriptor.pins.size() == 2 &&
        descriptor.pins[0] != static_cast<uint8_t>(descriptor.pins[1] + 1))
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "RP2040 clocked built-ins currently require adjacent pins ordered as [data, clock]");
    }
#endif

    if (!isBuiltinStripType(descriptor.type))
    {
        result.addIssue(descriptor.key, OutputErrorCode::BuilderNotFound,
                        "No built-in strip builder matches the configured type");
    }
}

void validateLightDescriptor(const OutputDescriptor& descriptor, OutputValidationResult& result)
{
    if (descriptor.pixelBacked)
    {
        result.addIssue(descriptor.key, OutputErrorCode::BuilderNotFound,
                        "Pixel-backed light builders are deferred in the built-in catalog");
    }

    if (descriptor.driver.empty())
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid, "Light output requires a driver");
    }

    if (descriptor.driver != "pwm")
    {
        result.addIssue(descriptor.key, OutputErrorCode::BuilderNotFound,
                        "No built-in light builder matches the configured driver");
    }

    if (descriptor.channelPins.empty())
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "Light output requires at least one mapped color channel pin");
    }
}

void validateAggregateDescriptor(const OutputDescriptor& descriptor, std::span<const OutputDescriptor> descriptors,
                                 OutputValidationResult& result)
{
    if (descriptor.members.empty())
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "Aggregate strip outputs require at least one member");
        return;
    }

    if (descriptor.topology != "linear")
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "Only linear aggregate topology is currently supported");
    }

    if (hasDuplicateMember(descriptor.members))
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid, "Aggregate strip members must be unique");
    }

    uint32_t totalLength = 0;
    for (const std::string& memberKey : descriptor.members)
    {
        if (stringEquals(memberKey, descriptor.key))
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "Aggregate strip outputs cannot reference themselves");
            continue;
        }

        const OutputDescriptor* memberDescriptor = nullptr;
        for (const OutputDescriptor& candidate : descriptors)
        {
            if (stringEquals(candidate.key, memberKey))
            {
                memberDescriptor = &candidate;
                break;
            }
        }

        if (memberDescriptor == nullptr)
        {
            const std::string message = "Aggregate strip member not found: " + memberKey;
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid, message);
            continue;
        }

        if (memberDescriptor->kind == OutputKind::AggregateStrip)
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "Aggregate strip members must reference strip or light outputs only");
            continue;
        }

        totalLength += memberDescriptor->addressableLength();
    }

    if (totalLength == 0)
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "Aggregate strip outputs require members with non-zero effective length");
    }
}

[[nodiscard]] BuiltinStripTransportSettings makeStripTransportSettings(const OutputDescriptor& descriptor)
{
    BuiltinStripTransportSettings settings{};

#if defined(ARDUINO_ARCH_RP2040) && !defined(NATIVE_BUILD)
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
[[nodiscard]] std::unique_ptr<lw::IPixelBus<OutputSurfaceColor>> makeStripBus(const OutputDescriptor& descriptor,
                                                                              typename TProtocol::SettingsType settings)
{
    const auto normalizedProtocolSettings = normalizeProtocolSettings<TProtocol>(std::move(settings));
    const auto normalizedTransportSettings = normalizeStripTransportSettings<TProtocol>(
        makeStripTransportSettings(descriptor), descriptor.length, normalizedProtocolSettings);
    auto transport = std::make_unique<BuiltinStripTransport>(normalizedTransportSettings);
    auto protocol = makeProtocol<TProtocol>(descriptor.length, normalizedProtocolSettings, *transport);
    auto bus = std::make_unique<lw::busses::ReferenceBus<OutputSurfaceColor>>(descriptor.length, std::move(protocol),
                                                                              std::move(transport));
    bus->begin();
    return bus;
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<OutputSurfaceColor>> buildStripOutput(const OutputDescriptor& descriptor)
{
    if (descriptor.type == "Ws2812x" || descriptor.type == "Tm1829")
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

    if (descriptor.type == "Tm1814")
    {
        lw::protocols::Tm1814ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
        settings.timing = toLumaWireTiming(descriptor.timing);
        return makeStripBus<lw::protocols::Tm1814ProtocolT<OutputSurfaceColor>>(descriptor, settings);
    }

    if (descriptor.type == "DotStar")
    {
        lw::protocols::Apa102ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
        return makeStripBus<lw::protocols::Apa102Protocol<OutputSurfaceColor, lw::Rgb8Color>>(descriptor, settings);
    }

    if (descriptor.type == "Lpd8806")
    {
        lw::protocols::Lpd8806ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
        return makeStripBus<lw::protocols::Lpd8806ProtocolT<OutputSurfaceColor>>(descriptor, settings);
    }

    if (descriptor.type == "Lpd6803")
    {
        lw::protocols::Lpd6803ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
        return makeStripBus<lw::protocols::Lpd6803ProtocolT<OutputSurfaceColor>>(descriptor, settings);
    }

    if (descriptor.type == "Ws2801")
    {
        lw::protocols::Ws2801ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
        return makeStripBus<lw::protocols::Ws2801ProtocolT<OutputSurfaceColor, lw::Rgb8Color>>(descriptor, settings);
    }

    if (descriptor.type == "P9813")
    {
        lw::protocols::P9813ProtocolSettings settings{};
        return makeStripBus<lw::protocols::P9813ProtocolT<OutputSurfaceColor>>(descriptor, settings);
    }

    return nullptr;
}

[[nodiscard]] BuiltinLightDriverSettings makeLightDriverSettings(const OutputDescriptor& descriptor)
{
    BuiltinLightDriverSettings settings{};

#if defined(ARDUINO_ARCH_RP2040) && !defined(NATIVE_BUILD)
    settings.pins['R'] = -1;
    settings.pins['G'] = -1;
    settings.pins['B'] = -1;
    settings.pins['W'] = -1;
    settings.pins['C'] = -1;

    for (const char channel : Detail::LightChannels)
    {
        const std::optional<uint8_t> pin = descriptor.channelPins.get(channel);
        settings.pins[channel] = pin.has_value() ? static_cast<int>(*pin) : -1;
    }
#else
    (void)descriptor;
#endif

    return settings;
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<OutputSurfaceColor>> buildLightOutput(const OutputDescriptor& descriptor)
{
    auto driver =
        std::make_unique<BuiltinLightDriver>(normalizeLightDriverSettings(makeLightDriverSettings(descriptor)));
    auto bus = std::make_unique<lw::busses::ReferenceLightBus<OutputSurfaceColor>>(std::move(driver));
    bus->begin();
    return bus;
}

} // namespace

BuiltOutput::BuiltOutput() = default;

BuiltOutput BuiltOutput::fromBus(OutputDescriptor descriptor, std::unique_ptr<lw::IPixelBus<OutputSurfaceColor>> bus)
{
    BuiltOutput builtOutput;
    builtOutput.descriptor = std::move(descriptor);
    builtOutput.output = std::make_unique<OutputRuntime>(std::move(bus));
    return builtOutput;
}

BuiltOutput::BuiltOutput(BuiltOutput&& other) noexcept = default;

BuiltOutput& BuiltOutput::operator=(BuiltOutput&& other) noexcept = default;

BuiltOutput::~BuiltOutput() = default;

bool OutputValidationResult::ok() const
{
    return issues.empty();
}

void OutputValidationResult::addIssue(std::string_view key, std::string_view code, std::string_view message)
{
    issues.push_back(OutputIssue{
        .key = std::string(key),
        .code = std::string(code),
        .message = std::string(message),
    });
}

bool OutputDescriptor::isAddressable() const
{
    return kind != OutputKind::AggregateStrip ? (kind == OutputKind::Strip || kind == OutputKind::Light) : true;
}

uint32_t OutputDescriptor::addressableLength() const
{
    switch (kind)
    {
        case OutputKind::Strip:
            return length;
        case OutputKind::Light:
            return 1;
        case OutputKind::AggregateStrip:
            return 0;
    }

    return 0;
}

bool BuiltOutput::isAddressable() const
{
    return output != nullptr && output->isAddressable();
}

uint32_t BuiltOutput::addressableLength() const
{
    return output == nullptr ? 0U : output->addressableLength();
}

bool BuiltOutput::isReadyToUpdate() const
{
    if (output == nullptr)
    {
        return false;
    }

    const lw::IPixelBus<OutputSurfaceColor>* bus = output->bus();
    return bus != nullptr && bus->isReadyToUpdate();
}

void BuiltOutput::show()
{
    if (output == nullptr)
    {
        return;
    }

    lw::IPixelBus<OutputSurfaceColor>* bus = output->bus();
    if (bus != nullptr)
    {
        bus->show();
    }
}

lw::PixelView<OutputSurfaceColor>* BuiltOutput::pixelsOrNull()
{
    if (output == nullptr)
    {
        return nullptr;
    }

    lw::IPixelBus<OutputSurfaceColor>* bus = output->bus();
    return bus == nullptr ? nullptr : &bus->pixels();
}

const lw::PixelView<OutputSurfaceColor>* BuiltOutput::pixelsOrNull() const
{
    if (output == nullptr)
    {
        return nullptr;
    }

    const lw::IPixelBus<OutputSurfaceColor>* bus = output->bus();
    return bus == nullptr ? nullptr : &bus->pixels();
}

bool OutputBuildResult::ok() const
{
    return issues.empty();
}

const BuiltOutput* OutputBuildResult::findByKey(std::string_view key) const
{
    return findDescriptorByKey(outputs, key);
}

BuiltOutput* OutputBuildResult::findByKey(std::string_view key)
{
    for (BuiltOutput& output : outputs)
    {
        if (stringEquals(key, output.descriptor.key))
        {
            return &output;
        }
    }

    return nullptr;
}

std::vector<OutputDescriptor> OutputFactory::descriptorsFromHardwareConfig(const HardwareConfig& config)
{
    std::vector<OutputDescriptor> descriptors;
    descriptors.reserve(config.outputs.size());

    for (const OutputConfig& outputConfig : config.outputs)
    {
        OutputDescriptor descriptor{};
        descriptor.kind = outputConfig.kind;

        switch (outputConfig.kind)
        {
            case OutputKind::Strip:
            {
                const StripOutputConfig& strip = std::get<StripOutputConfig>(outputConfig.value);
                descriptor.key = strip.key;
                descriptor.enabled = strip.enabled;
                descriptor.type = strip.type;
                descriptor.length = strip.length;
                descriptor.reversed = strip.reversed;
                descriptor.invertedOutput = strip.invertedOutput;
                descriptor.invertGamma = strip.invertGamma;
                descriptor.gammaMethod = strip.gammaMethod;
                descriptor.autoWhiteLevel = strip.autoWhiteLevel;
                descriptor.colorOrder = strip.colorOrder;
                descriptor.protocolColorModel = strip.protocolColorModel;
                descriptor.timing = strip.timing;
                descriptor.idleHigh = strip.idleHigh;
                descriptor.pioUnit = strip.pioUnit;
                descriptor.frequencyKHz = strip.frequencyKHz;
                if (strip.pin.has_value())
                {
                    descriptor.pins.push_back(*strip.pin);
                }
                if (strip.pins.has_value())
                {
                    descriptor.pins.assign(strip.pins->begin(), strip.pins->end());
                }
                break;
            }

            case OutputKind::Light:
            {
                const LightOutputConfig& light = std::get<LightOutputConfig>(outputConfig.value);
                descriptor.key = light.key;
                descriptor.enabled = light.enabled;
                descriptor.driver = light.driver;
                descriptor.providerId = light.providerId;
                descriptor.channelPins = light.channelPins;
                descriptor.pixelBacked = light.pixelBacked;
                break;
            }

            case OutputKind::AggregateStrip:
            {
                const AggregateStripOutputConfig& aggregate = std::get<AggregateStripOutputConfig>(outputConfig.value);
                descriptor.key = aggregate.key;
                descriptor.enabled = aggregate.enabled;
                descriptor.members.reserve(aggregate.members.size());
                for (const std::string& member : aggregate.members)
                {
                    descriptor.members.push_back(member);
                }
                descriptor.topology = aggregate.topology;
                break;
            }
        }

        descriptors.push_back(std::move(descriptor));
    }

    return descriptors;
}

OutputValidationResult OutputFactory::validate(const HardwareConfig& config)
{
    const std::vector<OutputDescriptor> descriptors = descriptorsFromHardwareConfig(config);
    return validate(descriptors);
}

OutputValidationResult OutputFactory::validate(std::span<const OutputDescriptor> descriptors)
{
    OutputValidationResult result{};

    for (std::size_t index = 0; index < descriptors.size(); ++index)
    {
        const OutputDescriptor& descriptor = descriptors[index];
        appendCommonDescriptorIssues(descriptor, result);

        for (std::size_t otherIndex = index + 1; otherIndex < descriptors.size(); ++otherIndex)
        {
            if (!descriptor.key.empty() && stringEquals(descriptor.key, descriptors[otherIndex].key))
            {
                const std::string message = "Duplicate output key: " + descriptor.key;
                result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid, message);
            }
        }

        switch (descriptor.kind)
        {
            case OutputKind::Strip:
                validateStripDescriptor(descriptor, result);
                break;
            case OutputKind::Light:
                validateLightDescriptor(descriptor, result);
                break;
            case OutputKind::AggregateStrip:
                validateAggregateDescriptor(descriptor, descriptors, result);
                break;
        }
    }

    return result;
}

OutputBuildResult OutputFactory::build(const HardwareConfig& config)
{
    const std::vector<OutputDescriptor> descriptors = descriptorsFromHardwareConfig(config);
    return build(descriptors);
}

OutputBuildResult OutputFactory::build(std::span<const OutputDescriptor> descriptors)
{
    OutputBuildResult result{};

    const OutputValidationResult validation = validate(descriptors);
    if (!validation.ok())
    {
        result.issues = validation.issues;
        return result;
    }

    result.outputs.reserve(descriptors.size());

    for (const OutputDescriptor& descriptor : descriptors)
    {
        if (descriptor.kind == OutputKind::AggregateStrip)
        {
            continue;
        }

        std::unique_ptr<lw::IPixelBus<OutputSurfaceColor>> output;

        if (descriptor.kind == OutputKind::Strip)
        {
            output = buildStripOutput(descriptor);
        }
        else if (descriptor.kind == OutputKind::Light)
        {
            output = buildLightOutput(descriptor);
        }

        if (output == nullptr)
        {
            result.issues.push_back(OutputIssue{
                .key = descriptor.key,
                .code = OutputErrorCode::BuilderNotFound,
                .message = "Built-in output builder could not construct the requested output",
            });
            result.outputs.clear();
            return result;
        }

        BuiltOutput builtOutput;
        builtOutput.descriptor = descriptor;
        builtOutput.output = std::make_unique<OutputRuntime>(std::move(output));
        result.outputs.push_back(std::move(builtOutput));
    }

    for (const OutputDescriptor& descriptor : descriptors)
    {
        if (descriptor.kind != OutputKind::AggregateStrip)
        {
            continue;
        }

        std::vector<lw::IPixelBus<OutputSurfaceColor>*> memberOutputs;
        memberOutputs.reserve(descriptor.members.size());

        for (const std::string& memberKey : descriptor.members)
        {
            BuiltOutput* member = result.findByKey(memberKey);
            if (member == nullptr || member->output == nullptr)
            {
                result.issues.push_back(OutputIssue{
                    .key = descriptor.key,
                    .code = OutputErrorCode::DescriptorInvalid,
                    .message = "Aggregate output member resolution failed during build",
                });
                result.outputs.clear();
                return result;
            }

            lw::IPixelBus<OutputSurfaceColor>* bus = outputBusOrNull(*member);
            if (bus == nullptr)
            {
                result.issues.push_back(OutputIssue{
                    .key = descriptor.key,
                    .code = OutputErrorCode::DescriptorInvalid,
                    .message = "Aggregate output member runtime is unavailable during build",
                });
                result.outputs.clear();
                return result;
            }

            memberOutputs.push_back(bus);
        }

        std::span<lw::IPixelBus<OutputSurfaceColor>*> memberSpan(memberOutputs.data(), memberOutputs.size());
        auto aggregate = std::make_unique<lw::busses::ReferenceAggregateBus<OutputSurfaceColor>>(memberSpan);
        aggregate->begin();

        BuiltOutput builtOutput;
        builtOutput.descriptor = descriptor;
        builtOutput.output = std::make_unique<OutputRuntime>(std::move(aggregate));
        result.outputs.push_back(std::move(builtOutput));
    }

    return result;
}

} // namespace PicoLED