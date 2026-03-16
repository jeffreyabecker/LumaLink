#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "ColorTypes.h"
#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/rendering/RenderingControlDisplayEncoding.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct SetSegmentDisplayCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.display.set";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","colors"],"properties":{"segmentKey":{"type":"string"},"colors":{"type":"string","description":"Encoded display colors in the form <component-order><bit-depth>:<base64>, for example rgb8:..., gbr16:..., or rgbcw8:.... Component order may use r, g, b, c, and w once each. 16-bit component values are big-endian."}}})json";

    std::string segmentKey;
    std::vector<Color> colors;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = ControlJsonCodecSupport::requireStringField(json, "colors", "Field 'colors' must be a string");
        if (!result.ok)
        {
            return result;
        }

        std::vector<Color> parsedColors;
        std::string error;
        if (!Detail::decodeDisplayColors(json["colors"] | "", parsedColors, error))
        {
            return ControlJsonCodecSupport::invalidPayload(std::move(error));
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static SetSegmentDisplayCommand fromJsonObject(const JsonObjectConst& json)
    {
        SetSegmentDisplayCommand command;
        command.segmentKey = json["segmentKey"] | "";
        std::string error;
        (void)Detail::decodeDisplayColors(json["colors"] | "", command.colors, error);
        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED