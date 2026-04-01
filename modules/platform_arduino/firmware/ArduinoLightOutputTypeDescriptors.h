#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "modules/platform_arduino/firmware/ArduinoOutputTypeDescriptorCommon.h"

namespace PicoLED
{

namespace ArduinoOutputTypeDescriptors
{

namespace Detail
{

inline constexpr std::array<std::string_view, 2> PwmLightResourceHints = {{"gpio-pin", "pwm-slice"}};

inline constexpr std::string_view ChannelPinsSchema =
    R"json({"type":"object","properties":{"r":{"type":"integer","minimum":0,"maximum":255},"g":{"type":"integer","minimum":0,"maximum":255},"b":{"type":"integer","minimum":0,"maximum":255},"w":{"type":"integer","minimum":0,"maximum":255},"c":{"type":"integer","minimum":0,"maximum":255}},"additionalProperties":false})json";

class PwmLightOutputTypeDescriptor final : public OutputTypeDescriptor
{
  public:
    PwmLightOutputTypeDescriptor()
        : OutputTypeDescriptor(OutputTypeMetadata{"pwm", "Built-in PWM light output",
                                                  std::span<const OutputTypePropertyMetadata>{Properties},
                                                  std::span<const std::string_view>{PwmLightResourceHints}})
    {
    }

    [[nodiscard]] bool matches(JsonObjectConst config) const override
    {
        return (config[MsgBus::Rendering::Detail::OutputJsonKeys::Driver] | "") == type();
    }

    std::unique_ptr<lw::IPixelBus<Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parsePwmLightConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildPwmLightOutput(*parsed);
    }

    [[nodiscard]] std::optional<MsgBus::MessageDispatchError> validate(JsonObjectConst config) const override
    {
        const auto parsed = parsePwmLightConfig(config, type());
        if (!parsed.has_value())
        {
            return parsed.error();
        }

        return std::nullopt;
    }

  private:
    inline static constexpr std::array<OutputTypePropertyMetadata, 3> Properties = {{
        {"id", OutputTypePropertyKind::String, true, "Output key"},
        {"drv", OutputTypePropertyKind::String, true, "Driver", std::nullopt, std::nullopt, {}, "pwm"},
        {"chan",
         OutputTypePropertyKind::Object,
         true,
         "Channel pins",
         std::nullopt,
         std::nullopt,
         {},
         {},
         ChannelPinsSchema},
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

} // namespace PicoLED