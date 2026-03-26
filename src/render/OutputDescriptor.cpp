#include "render/OutputDescriptor.h"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>
#include <utility>

#include "PicoLedBuild.h"

namespace PicoLED
{

namespace
{

constexpr std::array<const char*, 6> RgbOrders = {"GRB", "RGB", "BRG", "RBG", "BGR", "GBR"};
constexpr std::array<const char*, 7> RgbwOrders = {"GRBW", "RGBW", "BRGW", "RBGW", "BGRW", "GBRW", "WRGB"};
constexpr std::array<const char*, 3> RgbcwOrders = {"RGBCW", "GRBCW", "BGRCW"};

[[nodiscard]] MessageDispatchError makeOutputError(std::string_view code, std::string message)
{
    return MessageDispatchError::failed(0, std::string(code), std::move(message));
}

[[nodiscard]] bool isOneWireStripType(const std::string_view type)
{
    return type == "Ws2812x" || type == "Tm1814" || type == "Tm1829" || type == "Ucs8903" || type == "Ucs8904";
}

[[nodiscard]] bool isClockedStripType(const std::string_view type)
{
    return type == "DotStar" || type == "Lpd8806" || type == "Lpd6803" || type == "Ws2801" || type == "P9813";
}

[[nodiscard]] bool isBuiltinStripType(const std::string_view type)
{
    return type == "Ws2812x" || type == "Tm1814" || type == "Tm1829" || type == "DotStar" || type == "Lpd8806" ||
           type == "Lpd6803" || type == "Ws2801" || type == "P9813";
}

[[nodiscard]] bool isValidOrder(const std::string_view order, const std::span<const char* const> validOrders)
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

void appendCommonDescriptorErrors(const OutputDescriptor& descriptor, std::vector<MessageDispatchError>& errors)
{
    if (descriptor.key.empty())
    {
        errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid, "Output key must not be empty"));
    }
}

void appendStripDescriptorErrors(const OutputDescriptor& descriptor, std::vector<MessageDispatchError>& errors)
{
    if (descriptor.length == 0)
    {
        errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid, "Strip outputs require length > 0"));
    }

    if (descriptor.type.empty())
    {
        errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid, "Strip outputs require a type"));
        return;
    }

    if (isOneWireStripType(descriptor.type) && descriptor.pins.size() != 1)
    {
        errors.push_back(
            makeOutputError(OutputErrorCode::DescriptorInvalid, "One-wire strip outputs require exactly one data pin"));
    }

    if (isOneWireStripType(descriptor.type) && !isValidOneWireTiming(descriptor.timing))
    {
        errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid,
                                         "One-wire strip outputs require a fully specified valid timing object"));
    }

    if (isClockedStripType(descriptor.type) && descriptor.pins.size() != 2)
    {
        errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid,
                                         "Clocked strip outputs require exactly two pins [data, clock]"));
    }

    if (usesUnsupportedStripOptions(descriptor))
    {
        errors.push_back(
            makeOutputError(OutputErrorCode::DescriptorInvalid,
                            "Built-in strip outputs do not yet support reversed, gamma, or autoWhiteLevel options"));
    }

    if (descriptor.protocolColorModel == "rgb")
    {
        if (!isValidOrder(descriptor.colorOrder, std::span<const char* const>{RgbOrders.data(), RgbOrders.size()}))
        {
            errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid,
                                             "RGB strip outputs require a valid 3-channel color order"));
        }
    }
    else if (descriptor.protocolColorModel == "rgbw")
    {
        if (!isValidOrder(descriptor.colorOrder, std::span<const char* const>{RgbwOrders.data(), RgbwOrders.size()}))
        {
            errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid,
                                             "RGBW strip outputs require a valid 4-channel color order"));
        }
    }
    else if (descriptor.protocolColorModel == "rgbcw")
    {
        if (!isValidOrder(descriptor.colorOrder, std::span<const char* const>{RgbcwOrders.data(), RgbcwOrders.size()}))
        {
            errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid,
                                             "RGBCW strip outputs require a valid 5-channel color order"));
        }
    }
    else
    {
        errors.push_back(
            makeOutputError(OutputErrorCode::DescriptorInvalid, "Unsupported protocolColorModel for strip output"));
    }

    if (descriptor.type == "Tm1814")
    {
        if (descriptor.protocolColorModel != "rgbw" || descriptor.colorOrder != "WRGB" || !descriptor.idleHigh)
        {
            errors.push_back(
                makeOutputError(OutputErrorCode::DescriptorInvalid, "Tm1814 requires rgbw, WRGB, and idleHigh=true"));
        }
    }

    if (descriptor.type == "Tm1829")
    {
        if (descriptor.protocolColorModel != "rgb" || !descriptor.idleHigh)
        {
            errors.push_back(
                makeOutputError(OutputErrorCode::DescriptorInvalid, "Tm1829 requires rgb and idleHigh=true"));
        }
    }

    if (descriptor.type == "DotStar" || descriptor.type == "Lpd8806" || descriptor.type == "Lpd6803" ||
        descriptor.type == "Ws2801" || descriptor.type == "P9813")
    {
        if (descriptor.protocolColorModel != "rgb")
        {
            errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid,
                                             "Clocked strip built-ins currently support rgb protocolColorModel only"));
        }
    }

#if defined(ARDUINO_ARCH_RP2040) && PICOLED_PLATFORM_ARDUINO
    if (isClockedStripType(descriptor.type) && descriptor.pins.size() == 2 &&
        descriptor.pins[0] != static_cast<uint8_t>(descriptor.pins[1] + 1))
    {
        errors.push_back(
            makeOutputError(OutputErrorCode::DescriptorInvalid,
                            "RP2040 clocked built-ins currently require adjacent pins ordered as [data, clock]"));
    }
#endif

    if (!isBuiltinStripType(descriptor.type))
    {
        errors.push_back(
            makeOutputError(OutputErrorCode::BuilderNotFound, "No built-in strip builder matches the configured type"));
    }
}

void appendLightDescriptorErrors(const OutputDescriptor& descriptor, std::vector<MessageDispatchError>& errors)
{
    if (descriptor.pixelBacked)
    {
        errors.push_back(makeOutputError(OutputErrorCode::BuilderNotFound,
                                         "Pixel-backed light builders are deferred in the built-in catalog"));
    }

    if (descriptor.driver.empty())
    {
        errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid, "Light output requires a driver"));
    }

    if (descriptor.driver != "pwm")
    {
        errors.push_back(makeOutputError(OutputErrorCode::BuilderNotFound,
                                         "No built-in light builder matches the configured driver"));
    }

    if (descriptor.channelPins.empty())
    {
        errors.push_back(makeOutputError(OutputErrorCode::DescriptorInvalid,
                                         "Light output requires at least one mapped color channel pin"));
    }
}

[[nodiscard]] OutputDescriptor projectOutputDescriptor(const OutputConfig& outputConfig)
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
    }

    return descriptor;
}

void appendDescriptorErrors(const OutputDescriptor& descriptor, std::vector<MessageDispatchError>& errors)
{
    appendCommonDescriptorErrors(descriptor, errors);

    switch (descriptor.kind)
    {
        case OutputKind::Strip:
            appendStripDescriptorErrors(descriptor, errors);
            break;

        case OutputKind::Light:
            appendLightDescriptorErrors(descriptor, errors);
            break;
    }
}

} // namespace

std::string_view outputConfigKey(const OutputConfig& outputConfig)
{
    return std::visit([](const auto& concreteConfig) -> std::string_view { return concreteConfig.key; },
                      outputConfig.value);
}

MessageDispatchResult<OutputDescriptor> makeOutputDescriptor(const OutputConfig& outputConfig)
{
    OutputDescriptor descriptor = projectOutputDescriptor(outputConfig);
    std::vector<MessageDispatchError> errors;
    appendDescriptorErrors(descriptor, errors);
    if (!errors.empty())
    {
        return std::unexpected(std::move(errors));
    }

    return descriptor;
}

MessageDispatchResult<std::vector<OutputDescriptor>> makeOutputDescriptors(const OutputsConfig& config)
{
    std::vector<OutputDescriptor> descriptors;
    descriptors.reserve(config.outputs.size());
    for (const OutputConfig& outputConfig : config.outputs)
    {
        descriptors.push_back(projectOutputDescriptor(outputConfig));
    }

    std::vector<MessageDispatchError> errors;
    for (std::size_t index = 0; index < descriptors.size(); ++index)
    {
        const OutputDescriptor& descriptor = descriptors[index];
        appendDescriptorErrors(descriptor, errors);

        for (std::size_t otherIndex = index + 1; otherIndex < descriptors.size(); ++otherIndex)
        {
            if (!descriptor.key.empty() && descriptor.key == descriptors[otherIndex].key)
            {
                errors.push_back(
                    makeOutputError(OutputErrorCode::DescriptorInvalid, "Duplicate output key: " + descriptor.key));
            }
        }
    }

    if (!errors.empty())
    {
        return std::unexpected(std::move(errors));
    }

    return descriptors;
}

} // namespace PicoLED