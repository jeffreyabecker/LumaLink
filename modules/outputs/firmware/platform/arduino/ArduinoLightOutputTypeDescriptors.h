#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptorCommon.h"

namespace lumalink
{

namespace ArduinoOutputTypeDescriptors
{

namespace Detail
{

inline constexpr std::array<std::string_view, 2> PwmLightResourceHints = {{"gpio-pin", "pwm-slice"}};

inline constexpr std::string_view ChannelPinsSchema =
    R"json({"type":"object","properties":{"r":{"type":"integer","title":"Red Pin","description":"GPIO pin used for the red channel.","minimum":0,"maximum":255},"g":{"type":"integer","title":"Green Pin","description":"GPIO pin used for the green channel.","minimum":0,"maximum":255},"b":{"type":"integer","title":"Blue Pin","description":"GPIO pin used for the blue channel.","minimum":0,"maximum":255},"w":{"type":"integer","title":"White Pin","description":"GPIO pin used for the white channel.","minimum":0,"maximum":255},"c":{"type":"integer","title":"Cool Pin","description":"GPIO pin used for the cool-white channel.","minimum":0,"maximum":255}},"additionalProperties":false})json";

class PwmLightOutputTypeDescriptor final : public OutputTypeDescriptor
{
  public:
    PwmLightOutputTypeDescriptor()
        : OutputTypeDescriptor(OutputTypeMetadata{
              .type = "pwm",
              .description = "Built-in PWM light output",
              .properties = std::vector<OutputTypePropertyMetadata>(Properties.begin(), Properties.end()),
              .resourceHints = std::vector<std::string>(PwmLightResourceHints.begin(), PwmLightResourceHints.end()),
          })
    {
    }

    [[nodiscard]] bool matches(JsonObjectConst config) const override
    {
        return (config[lumalink::rendering_json::Detail::OutputJsonKeys::Driver] | "") == type();
    }

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parsePwmLightConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildPwmLightOutput(*parsed);
    }

    [[nodiscard]] std::optional<MessageDispatchError> validate(JsonObjectConst config) const override
    {
        const auto parsed = parsePwmLightConfig(config, type());
        if (!parsed.has_value())
        {
            return parsed.error();
        }

        return std::nullopt;
    }

  private:
    inline static const std::array<OutputTypePropertyMetadata, 3> Properties = {{
        {"id", OutputTypePropertyKind::String, true, "Output ID",
         "Unique key used to identify this output configuration."},
        {"drv",
         OutputTypePropertyKind::String,
         true,
         "Driver",
         "Registered driver identifier for this light output.",
         std::nullopt,
         std::nullopt,
         {},
         "pwm"},
        {"chan",
         OutputTypePropertyKind::Object,
         true,
         "Channel Pins",
         "GPIO pins assigned to each PWM light channel.",
         std::nullopt,
         std::nullopt,
         {},
         {},
         std::string(ChannelPinsSchema)},
    }};
};

} // namespace Detail

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeArduinoLightOutputTypeDescriptors()
{
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors;
    descriptors.push_back(std::make_unique<Detail::PwmLightOutputTypeDescriptor>());
    return descriptors;
}

} // namespace ArduinoOutputTypeDescriptors

} // namespace lumalink