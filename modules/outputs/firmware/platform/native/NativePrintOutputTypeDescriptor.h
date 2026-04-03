#pragma once

#include <array>

#include "module/OutputTypeDescriptor.h"
#include "modules/outputs/firmware/platform/native/NativeOutputDescriptorCommon.h"

namespace PicoLED::NativeOutputTypeDescriptors::Detail
{

inline constexpr std::array<OutputTypePropertyMetadata, 3> NativePrintStripProperties = {{
    {"id", OutputTypePropertyKind::String, true, "Output ID", "Unique key used to identify this output configuration."},
    {"tp",
     OutputTypePropertyKind::String,
     true,
     "Output Type",
     "Registered output type identifier for this configuration.",
     std::nullopt,
     std::nullopt,
     {},
     "print"},
    {"len", OutputTypePropertyKind::Integer, true, "Strip Length", "Number of addressable pixels on this output.", 1},
}};

class NativePrintOutputTypeDescriptor final : public OutputTypeDescriptor
{
  public:
    NativePrintOutputTypeDescriptor()
        : OutputTypeDescriptor(
              OutputTypeMetadata{"print",
                                 "Native console print strip output",
                                 std::span<const OutputTypePropertyMetadata>{NativePrintStripProperties},
                                 {}})
    {
    }

    [[nodiscard]] bool matches(JsonObjectConst config) const override
    {
        return (config[RenderingJson::Detail::OutputJsonKeys::Type] | "") == type();
    }

    std::unique_ptr<lw::IPixelBus<Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = parseNativePrintStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return buildPrintStripOutput(*parsed);
    }

    [[nodiscard]] std::optional<MessageDispatchError> validate(JsonObjectConst config) const override
    {
        const auto parsed = parseNativePrintStripConfig(config, type());
        if (!parsed.has_value())
        {
            return parsed.error();
        }

        return std::nullopt;
    }
};

} // namespace PicoLED::NativeOutputTypeDescriptors::Detail