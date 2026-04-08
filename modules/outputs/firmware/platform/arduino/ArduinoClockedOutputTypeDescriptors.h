#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptorCommon.h"

namespace lumalink
{

namespace ArduinoOutputTypeDescriptors
{

namespace Detail
{

inline constexpr std::array<std::string_view, 2> ClockedResourceHints = {{"gpio-pin", "spi-bus"}};

[[nodiscard]] inline std::expected<BuiltinStripConfig, MessageDispatchError>
parseClockedStripConfig(JsonObjectConst config, const std::string_view expectedType)
{
    auto parsed = parseStripConfig(config, expectedType);
    if (!parsed.has_value())
    {
        return parsed;
    }

    if (stableColorOrderCString(*parsed) == nullptr)
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                            "Strip output requires a valid color order"));
    }

    return parsed;
}

[[nodiscard]] inline std::optional<MessageDispatchError>
validateClockedStripConstraints(const BuiltinStripConfig& config)
{
    if (config.pins.size() != 2)
    {
        return MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                            "Clocked strip outputs require exactly two pins [data, clock]");
    }

    if (config.protocolColorModel != "rgb")
    {
        return MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                            "Clocked strip built-ins currently support rgb protocolColorModel only");
    }

#if defined(ARDUINO_ARCH_RP2040)
    if (config.pins[0] != static_cast<uint8_t>(config.pins[1] + 1))
    {
        return MessageDispatchError::failed(
            0, std::string(OutputErrorCode::DescriptorInvalid),
            "RP2040 clocked built-ins currently require adjacent pins ordered as [data, clock]");
    }
#endif

    return std::nullopt;
}

class ClockedStripOutputTypeDescriptor : public OutputTypeDescriptor
{
  public:
    ClockedStripOutputTypeDescriptor(std::string_view type, std::string_view description)
        : OutputTypeDescriptor(OutputTypeMetadata{
              .type = std::string(type),
              .description = std::string(description),
              .properties = std::vector<OutputTypePropertyMetadata>(Properties.begin(), Properties.end()),
              .resourceHints = std::vector<std::string>(ClockedResourceHints.begin(), ClockedResourceHints.end()),
          })
    {
    }

    [[nodiscard]] bool matches(JsonObjectConst config) const override
    {
        return (config[lumalink::rendering_json::Detail::OutputJsonKeys::Type] | "") == type();
    }

    [[nodiscard]] std::optional<MessageDispatchError> validate(JsonObjectConst config) const override
    {
        const auto parsed = parseClockedStripConfig(config, type());
        if (!parsed.has_value())
        {
            return parsed.error();
        }

        return validateClockedStripConstraints(*parsed);
    }

  protected:
    inline static const std::array<OutputTypePropertyMetadata, 7> Properties = {{
        {"id", OutputTypePropertyKind::String, true, "Output ID",
         "Unique key used to identify this output configuration."},
        {"tp", OutputTypePropertyKind::String, true, "Output Type",
         "Registered output type identifier for this configuration."},
        {"len", OutputTypePropertyKind::Integer, true, "Strip Length", "Number of addressable pixels on this output.",
         1},
        {"inv", OutputTypePropertyKind::Boolean, false, "Invert Output",
         "Whether the output signal should be inverted."},
        {"ord", OutputTypePropertyKind::String, true, "Color Order", "Channel ordering expected by the target strip."},
        {"pins", OutputTypePropertyKind::Array, true, "Data And Clock Pins", "GPIO pins ordered as [data, clock]."},
        {"freq", OutputTypePropertyKind::Integer, false, "Clock Rate KHz",
         "Clock rate for the strip transport in kilohertz.", 0},
    }};
};

class DotStarOutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    DotStarOutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("DotStar", "Built-in DotStar strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseClockedStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildDotStarStripOutput(*parsed);
    }
};

class Lpd8806OutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    Lpd8806OutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("Lpd8806", "Built-in LPD8806 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseClockedStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildLpd8806StripOutput(*parsed);
    }
};

class Lpd6803OutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    Lpd6803OutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("Lpd6803", "Built-in LPD6803 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseClockedStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildLpd6803StripOutput(*parsed);
    }
};

class Ws2801OutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    Ws2801OutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("Ws2801", "Built-in WS2801 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseClockedStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildWs2801StripOutput(*parsed);
    }
};

class P9813OutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    P9813OutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("P9813", "Built-in P9813 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseClockedStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildP9813StripOutput(*parsed);
    }
};

} // namespace Detail

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeArduinoClockedOutputTypeDescriptors()
{
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors;
    descriptors.push_back(std::make_unique<Detail::DotStarOutputTypeDescriptor>());
    descriptors.push_back(std::make_unique<Detail::Lpd8806OutputTypeDescriptor>());
    descriptors.push_back(std::make_unique<Detail::Lpd6803OutputTypeDescriptor>());
    descriptors.push_back(std::make_unique<Detail::Ws2801OutputTypeDescriptor>());
    descriptors.push_back(std::make_unique<Detail::P9813OutputTypeDescriptor>());
    return descriptors;
}

} // namespace ArduinoOutputTypeDescriptors

} // namespace lumalink