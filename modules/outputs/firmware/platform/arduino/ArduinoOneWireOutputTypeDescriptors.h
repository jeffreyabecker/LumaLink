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

inline constexpr std::array<std::string_view, 4> OneWireResourceHints = {
    {"gpio-pin", "pio-unit", "pio-state-machine", "dma-channel"}};

inline constexpr std::string_view TimingSchema =
    R"json({"type":"object","required":["tah","tal","tbh","tbl","rst","cad"],"properties":{"tah":{"type":"integer","title":"T0H Nanoseconds","description":"High time for a logical 0 bit in nanoseconds.","minimum":0},"tal":{"type":"integer","title":"T0L Nanoseconds","description":"Low time for a logical 0 bit in nanoseconds.","minimum":0},"tbh":{"type":"integer","title":"T1H Nanoseconds","description":"High time for a logical 1 bit in nanoseconds.","minimum":0},"tbl":{"type":"integer","title":"T1L Nanoseconds","description":"Low time for a logical 1 bit in nanoseconds.","minimum":0},"rst":{"type":"integer","title":"Reset Nanoseconds","description":"Latch or reset duration between frames in nanoseconds.","minimum":0},"cad":{"type":"integer","title":"Timing Cadence","description":"Protocol cadence used to encode timing values.","enum":[3,4]}}})json";

[[nodiscard]] inline StripTimingSettings defaultTimingForType(const std::string_view type)
{
    if (type == "Tm1814")
    {
        return StripTimingSettings{360, 720, 720, 360, 200000, 3};
    }

    if (type == "Tm1829")
    {
        return StripTimingSettings{300, 800, 800, 300, 500000, 3};
    }

    return StripTimingSettings{};
}

[[nodiscard]] inline std::expected<BuiltinStripConfig, MessageDispatchError>
parseOneWireStripConfig(JsonObjectConst config, const std::string_view expectedType)
{
    auto parsed = parseStripConfig(config, expectedType);
    if (!parsed.has_value())
    {
        return parsed;
    }

    parsed->timing = defaultTimingForType(expectedType);

    using namespace lumalink::rendering_json::Detail;
    const JsonObjectConst timing = config[OutputJsonKeys::Timing].as<JsonObjectConst>();
    if (!timing.isNull())
    {
        parsed->timing.t0hNs = timing[OutputJsonKeys::T0hNs] | parsed->timing.t0hNs;
        parsed->timing.t0lNs = timing[OutputJsonKeys::T0lNs] | parsed->timing.t0lNs;
        parsed->timing.t1hNs = timing[OutputJsonKeys::T1hNs] | parsed->timing.t1hNs;
        parsed->timing.t1lNs = timing[OutputJsonKeys::T1lNs] | parsed->timing.t1lNs;
        parsed->timing.resetNs = timing[OutputJsonKeys::ResetNs] | parsed->timing.resetNs;
        parsed->timing.cadence = static_cast<uint8_t>(timing[OutputJsonKeys::Cadence] | parsed->timing.cadence);
    }

    if (parsed->timing.t0hNs == 0 || parsed->timing.t0lNs == 0 || parsed->timing.t1hNs == 0 ||
        parsed->timing.t1lNs == 0 || parsed->timing.resetNs == 0 ||
        (parsed->timing.cadence != 3 && parsed->timing.cadence != 4))
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                            "One-wire strip outputs require a valid timing object"));
    }

    if (stableColorOrderCString(*parsed) == nullptr)
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                            "Strip output requires a valid color order"));
    }

    return parsed;
}

[[nodiscard]] inline std::optional<MessageDispatchError>
validateOneWireStripConstraints(const BuiltinStripConfig& config, const std::string_view type)
{
    if (config.pins.size() != 1)
    {
        return MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                            "One-wire strip outputs require exactly one data pin");
    }

    if (type == "Tm1814" && (config.protocolColorModel != "rgbw" || config.colorOrder != "WRGB" || !config.idleHigh))
    {
        return MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                            "Tm1814 requires rgbw, WRGB, and idleHigh=true");
    }

    if (type == "Tm1829" && (config.protocolColorModel != "rgb" || !config.idleHigh))
    {
        return MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                            "Tm1829 requires rgb and idleHigh=true");
    }

    return std::nullopt;
}

class BuiltinOneWireStripOutputTypeDescriptor : public OutputTypeDescriptor
{
  public:
    BuiltinOneWireStripOutputTypeDescriptor(std::string_view type, std::string_view description)
        : OutputTypeDescriptor(OutputTypeMetadata{
              .type = std::string(type),
              .description = std::string(description),
              .properties = std::vector<OutputTypePropertyMetadata>(Properties.begin(), Properties.end()),
              .resourceHints = std::vector<std::string>(OneWireResourceHints.begin(), OneWireResourceHints.end()),
          })
    {
    }

    [[nodiscard]] bool matches(JsonObjectConst config) const override
    {
        return (config[lumalink::rendering_json::Detail::OutputJsonKeys::Type] | "") == type();
    }

    [[nodiscard]] std::optional<MessageDispatchError> validate(JsonObjectConst config) const override
    {
        const auto parsed = parseOneWireStripConfig(config, type());
        if (!parsed.has_value())
        {
            return parsed.error();
        }

        return validateOneWireStripConstraints(*parsed, type());
    }

  protected:
    inline static const std::array<OutputTypePropertyMetadata, 9> Properties = {{
        {"id", OutputTypePropertyKind::String, true, "Output ID",
         "Unique key used to identify this output configuration."},
        {"tp", OutputTypePropertyKind::String, true, "Output Type",
         "Registered output type identifier for this configuration."},
        {"len", OutputTypePropertyKind::Integer, true, "Strip Length", "Number of addressable pixels on this output.",
         1},
        {"inv", OutputTypePropertyKind::Boolean, false, "Invert Output",
         "Whether the output signal should be inverted."},
        {"ord", OutputTypePropertyKind::String, true, "Color Order", "Channel ordering expected by the target strip."},
        {"pcm", OutputTypePropertyKind::String, true, "Protocol Color Model",
         "Protocol color model required by the target strip."},
        {"tim",
         OutputTypePropertyKind::Object,
         true,
         "One-Wire Timing",
         "Per-bit timing configuration for the one-wire transport.",
         std::nullopt,
         std::nullopt,
         {},
         {},
         std::string(TimingSchema)},
        {"idh", OutputTypePropertyKind::Boolean, false, "Idle High",
         "Whether the line should idle high between frames."},
        {"pin", OutputTypePropertyKind::Integer, true, "Data Pin", "GPIO pin used for one-wire data output.", 0, 255},
    }};
};

class Ws2812xOutputTypeDescriptor final : public BuiltinOneWireStripOutputTypeDescriptor
{
  public:
    Ws2812xOutputTypeDescriptor() : BuiltinOneWireStripOutputTypeDescriptor("Ws2812x", "Built-in one-wire strip output")
    {
    }

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseOneWireStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildBuiltinOneWireStripOutput(*parsed);
    }
};

class Tm1829OutputTypeDescriptor final : public BuiltinOneWireStripOutputTypeDescriptor
{
  public:
    Tm1829OutputTypeDescriptor() : BuiltinOneWireStripOutputTypeDescriptor("Tm1829", "Built-in TM1829 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseOneWireStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildBuiltinOneWireStripOutput(*parsed);
    }
};

class Tm1814OutputTypeDescriptor final : public BuiltinOneWireStripOutputTypeDescriptor
{
  public:
    Tm1814OutputTypeDescriptor() : BuiltinOneWireStripOutputTypeDescriptor("Tm1814", "Built-in TM1814 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseOneWireStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildTm1814StripOutput(*parsed);
    }
};

} // namespace Detail

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeArduinoOneWireOutputTypeDescriptors()
{
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors;
    descriptors.push_back(std::make_unique<Detail::Ws2812xOutputTypeDescriptor>());
    descriptors.push_back(std::make_unique<Detail::Tm1829OutputTypeDescriptor>());
    descriptors.push_back(std::make_unique<Detail::Tm1814OutputTypeDescriptor>());
    return descriptors;
}

} // namespace ArduinoOutputTypeDescriptors

} // namespace lumalink