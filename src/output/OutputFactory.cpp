#include "output/OutputFactory.h"

#include <algorithm>
#include <array>
#include <utility>

namespace PicoLED
{

namespace
{

#if defined(NATIVE_BUILD) || defined(UNIT_TEST) || defined(ARDUINO_ARCH_NATIVE)
class NativePixelBus : public lw::IPixelBus<Color>
{
  public:
    explicit NativePixelBus(const std::size_t pixelCount)
        : pixelsStorage_(pixelCount), pixelChunks_{std::span<Color>{pixelsStorage_.data(), pixelsStorage_.size()}},
          pixels_(std::span<typename lw::PixelView<Color>::ChunkType>{pixelChunks_.data(), pixelChunks_.size()})
    {
    }

    void begin() override { begun_ = true; }

    void show() override { shown_ = begun_; }

    [[nodiscard]] bool isReadyToUpdate() const override { return true; }

    lw::PixelView<Color>& pixels() override { return pixels_; }

    const lw::PixelView<Color>& pixels() const override { return pixels_; }

  private:
    std::vector<Color> pixelsStorage_;
    std::array<typename lw::PixelView<Color>::ChunkType, 1> pixelChunks_;
    lw::PixelView<Color> pixels_;
    bool begun_ = false;
    bool shown_ = false;
};
#else
using OneWireRgbProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgb8Color>;
using OneWireRgbwProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgbw8Color>;
using OneWireRgbcwProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgbcw8Color>;

#if defined(ARDUINO_ARCH_RP2040)
using BuiltinStripTransport = lw::transports::rp2040::RpPioTransport;
using BuiltinLightDriver = lw::transports::rp2040::RpPwmLightDriver<Color>;
#else
using BuiltinStripTransport = lw::transports::NilTransport;
using BuiltinLightDriver = lw::transports::NilLightDriver<Color>;
#endif

using BuiltinStripTransportSettings = typename BuiltinStripTransport::TransportSettingsType;
using BuiltinLightDriverSettings = typename BuiltinLightDriver::LightDriverSettingsType;
#endif

constexpr std::array<const char*, 6> RgbOrders = {"GRB", "RGB", "BRG", "RBG", "BGR", "GBR"};
constexpr std::array<const char*, 7> RgbwOrders = {"GRBW", "RGBW", "BRGW", "RBGW", "BGRW", "GBRW", "WRGB"};
constexpr std::array<const char*, 3> RgbcwOrders = {"RGBCW", "GRBCW", "BGRCW"};
constexpr std::array<const char*, 12> Ws2812xTimingProfiles = {"generic400", "generic800", "ws2811", "ws2813",
                                                               "sk6812",     "lc8812",     "ws2816", "ws2818",
                                                               "apa106",     "tx1812",     "gs1903", "tm1829"};

[[nodiscard]] bool stringEquals(std::string_view left, std::string_view right)
{
    return left == right;
}

[[nodiscard]] std::string toStdString(const String& value)
{
    return std::string(value.c_str());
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

[[nodiscard]] bool isSupportedTimingProfile(std::string_view timingProfile)
{
    return isValidOrder(timingProfile,
                        std::span<const char* const>(Ws2812xTimingProfiles.data(), Ws2812xTimingProfiles.size()));
}

[[nodiscard]] std::size_t requiredPinsForLight(const LightType lightType)
{
    switch (lightType)
    {
        case LightType::Switch:
        case LightType::Dimmer:
            return 1;
        case LightType::Cct:
            return 2;
        case LightType::Rgb:
            return 3;
        case LightType::Rgbw:
            return 4;
    }

    return 1;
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

    if (isClockedStripType(descriptor.type) && descriptor.pins.size() != 2)
    {
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                        "Clocked strip outputs require exactly two pins [data, clock]");
    }

    if (descriptor.protocolColorModel == "rgb")
    {
        if (!isValidOrder(descriptor.colorOrder, std::span<const char* const>(RgbOrders.data(), RgbOrders.size())))
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "RGB strip outputs require a valid 3-channel color order");
        }
    }
    else if (descriptor.protocolColorModel == "rgbw")
    {
        if (!isValidOrder(descriptor.colorOrder, std::span<const char* const>(RgbwOrders.data(), RgbwOrders.size())))
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "RGBW strip outputs require a valid 4-channel color order");
        }
    }
    else if (descriptor.protocolColorModel == "rgbcw")
    {
        if (!isValidOrder(descriptor.colorOrder, std::span<const char* const>(RgbcwOrders.data(), RgbcwOrders.size())))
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

    if (descriptor.type == "Ws2812x")
    {
        if (!isSupportedTimingProfile(descriptor.timingProfile))
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "Ws2812x requires a supported timingProfile");
        }
    }

    if (descriptor.type == "Tm1814")
    {
        if (descriptor.protocolColorModel != "rgbw" || descriptor.colorOrder != "WRGB" ||
            descriptor.timingProfile != "tm1814" || !descriptor.idleHigh)
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "Tm1814 requires rgbw, WRGB, tm1814 timing, and idleHigh=true");
        }
    }

    if (descriptor.type == "Tm1829")
    {
        if (descriptor.protocolColorModel != "rgb" || descriptor.timingProfile != "tm1829" || !descriptor.idleHigh)
        {
            result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid,
                            "Tm1829 requires rgb, tm1829 timing, and idleHigh=true");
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

    const std::size_t requiredPinCount = requiredPinsForLight(descriptor.lightType);
    if (descriptor.pins.size() != requiredPinCount)
    {
        const std::string message =
            "Light output requires " + std::to_string(requiredPinCount) + " pin(s) for the selected lightType";
        result.addIssue(descriptor.key, OutputErrorCode::DescriptorInvalid, message);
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

#if !defined(NATIVE_BUILD) && !defined(UNIT_TEST) && !defined(ARDUINO_ARCH_NATIVE)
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
    settings.channelOrder = descriptor.colorOrder.c_str();
    settings.idleHigh = descriptor.idleHigh;

    if (descriptor.timingProfile == "generic400")
    {
        settings.timing = lw::transports::timing::Generic400;
    }
    else if (descriptor.timingProfile == "ws2811")
    {
        settings.timing = lw::transports::timing::Ws2811;
    }
    else if (descriptor.timingProfile == "ws2813")
    {
        settings.timing = lw::transports::timing::Ws2813;
    }
    else if (descriptor.timingProfile == "sk6812")
    {
        settings.timing = lw::transports::timing::Sk6812;
    }
    else if (descriptor.timingProfile == "lc8812")
    {
        settings.timing = lw::transports::timing::Lc8812;
    }
    else if (descriptor.timingProfile == "ws2816")
    {
        settings.timing = lw::transports::timing::Ws2816;
    }
    else if (descriptor.timingProfile == "ws2818")
    {
        settings.timing = lw::transports::timing::Ws2818;
    }
    else if (descriptor.timingProfile == "apa106")
    {
        settings.timing = lw::transports::timing::Apa106;
    }
    else if (descriptor.timingProfile == "tx1812")
    {
        settings.timing = lw::transports::timing::Tx1812;
    }
    else if (descriptor.timingProfile == "gs1903")
    {
        settings.timing = lw::transports::timing::Gs1903;
    }
    else if (descriptor.timingProfile == "tm1829")
    {
        settings.timing = lw::transports::timing::Tm1829;
    }
    else
    {
        settings.timing = lw::transports::timing::Generic800;
    }

    return settings;
}

template <typename TProtocol>
[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> makeStripBus(const OutputDescriptor& descriptor,
                                                                 typename TProtocol::SettingsType settings)
{
    auto bus = std::make_unique<lw::busses::PixelBus<TProtocol, BuiltinStripTransport>>(
        descriptor.length, std::move(settings), makeStripTransportSettings(descriptor));
    bus->begin();
    return bus;
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildStripOutput(const OutputDescriptor& descriptor)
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
        settings.channelOrder = descriptor.colorOrder.c_str();
        settings.timing = lw::transports::timing::Tm1814;
        return makeStripBus<lw::protocols::Tm1814ProtocolT<Color>>(descriptor, settings);
    }

    if (descriptor.type == "DotStar")
    {
        lw::protocols::Apa102ProtocolSettings settings{};
        settings.channelOrder = descriptor.colorOrder.c_str();
        return makeStripBus<lw::protocols::Apa102Protocol<Color, lw::Rgb8Color>>(descriptor, settings);
    }

    if (descriptor.type == "Lpd8806")
    {
        lw::protocols::Lpd8806ProtocolSettings settings{};
        settings.channelOrder = descriptor.colorOrder.c_str();
        return makeStripBus<lw::protocols::Lpd8806ProtocolT<Color>>(descriptor, settings);
    }

    if (descriptor.type == "Lpd6803")
    {
        lw::protocols::Lpd6803ProtocolSettings settings{};
        settings.channelOrder = descriptor.colorOrder.c_str();
        return makeStripBus<lw::protocols::Lpd6803ProtocolT<Color>>(descriptor, settings);
    }

    if (descriptor.type == "Ws2801")
    {
        lw::protocols::Ws2801ProtocolSettings settings{};
        settings.channelOrder = descriptor.colorOrder.c_str();
        return makeStripBus<lw::protocols::Ws2801ProtocolT<Color, lw::Rgb8Color>>(descriptor, settings);
    }

    if (descriptor.type == "P9813")
    {
        lw::protocols::P9813ProtocolSettings settings{};
        return makeStripBus<lw::protocols::P9813ProtocolT<Color>>(descriptor, settings);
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

    if (descriptor.lightType == LightType::Switch || descriptor.lightType == LightType::Dimmer)
    {
        settings.pins['W'] = descriptor.pins.empty() ? -1 : descriptor.pins[0];
    }
    else if (descriptor.lightType == LightType::Cct)
    {
        settings.pins['W'] = descriptor.pins.size() > 0 ? descriptor.pins[0] : -1;
        settings.pins['C'] = descriptor.pins.size() > 1 ? descriptor.pins[1] : -1;
    }
    else if (descriptor.lightType == LightType::Rgb)
    {
        settings.pins['R'] = descriptor.pins.size() > 0 ? descriptor.pins[0] : -1;
        settings.pins['G'] = descriptor.pins.size() > 1 ? descriptor.pins[1] : -1;
        settings.pins['B'] = descriptor.pins.size() > 2 ? descriptor.pins[2] : -1;
    }
    else if (descriptor.lightType == LightType::Rgbw)
    {
        settings.pins['R'] = descriptor.pins.size() > 0 ? descriptor.pins[0] : -1;
        settings.pins['G'] = descriptor.pins.size() > 1 ? descriptor.pins[1] : -1;
        settings.pins['B'] = descriptor.pins.size() > 2 ? descriptor.pins[2] : -1;
        settings.pins['W'] = descriptor.pins.size() > 3 ? descriptor.pins[3] : -1;
    }
#else
    (void)descriptor;
#endif

    return settings;
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildLightOutput(const OutputDescriptor& descriptor)
{
    auto bus = std::make_unique<lw::busses::LightBus<Color, BuiltinLightDriver>>(makeLightDriverSettings(descriptor));
    bus->begin();
    return bus;
}
#else
[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildStripOutput(const OutputDescriptor& descriptor)
{
    auto bus = std::make_unique<NativePixelBus>(descriptor.length);
    bus->begin();
    return bus;
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildLightOutput(const OutputDescriptor&)
{
    auto bus = std::make_unique<NativePixelBus>(1U);
    bus->begin();
    return bus;
}
#endif

} // namespace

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
    return output != nullptr;
}

uint32_t BuiltOutput::addressableLength() const
{
    return output == nullptr ? 0U : output->pixels().size();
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
                descriptor.key = toStdString(strip.key);
                descriptor.enabled = strip.enabled;
                descriptor.type = toStdString(strip.type);
                descriptor.length = strip.length;
                descriptor.reversed = strip.reversed;
                descriptor.invertedOutput = strip.invertedOutput;
                descriptor.invertGamma = strip.invertGamma;
                descriptor.gammaMethod = toStdString(strip.gammaMethod);
                descriptor.autoWhiteLevel = toStdString(strip.autoWhiteLevel);
                descriptor.colorOrder = toStdString(strip.colorOrder);
                descriptor.protocolColorModel = toStdString(strip.protocolColorModel);
                descriptor.timingProfile = toStdString(strip.timingProfile);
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
                descriptor.key = toStdString(light.key);
                descriptor.enabled = light.enabled;
                descriptor.lightType = light.lightType;
                descriptor.providerId = toStdString(light.providerId);
                descriptor.pixelBacked = light.pixelBacked;
                descriptor.pins = light.pins;
                break;
            }

            case OutputKind::AggregateStrip:
            {
                const AggregateStripOutputConfig& aggregate = std::get<AggregateStripOutputConfig>(outputConfig.value);
                descriptor.key = toStdString(aggregate.key);
                descriptor.enabled = aggregate.enabled;
                descriptor.members.reserve(aggregate.members.size());
                for (const String& member : aggregate.members)
                {
                    descriptor.members.push_back(toStdString(member));
                }
                descriptor.topology = toStdString(aggregate.topology);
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

        std::unique_ptr<lw::IPixelBus<Color>> output;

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

        result.outputs.push_back(BuiltOutput{
            .descriptor = descriptor,
            .output = std::move(output),
        });
    }

    for (const OutputDescriptor& descriptor : descriptors)
    {
        if (descriptor.kind != OutputKind::AggregateStrip)
        {
            continue;
        }

        std::vector<lw::IPixelBus<Color>*> memberOutputs;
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

            memberOutputs.push_back(member->output.get());
        }

        std::span<lw::IPixelBus<Color>*> memberSpan(memberOutputs.data(), memberOutputs.size());
        auto aggregate = std::make_unique<lw::busses::AggregateBus<Color>>(memberSpan);
        aggregate->begin();

        result.outputs.push_back(BuiltOutput{
            .descriptor = descriptor,
            .output = std::move(aggregate),
        });
    }

    return result;
}

} // namespace PicoLED