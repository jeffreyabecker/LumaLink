#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "config/RenderingConfigs.h"
#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/rendering/RenderingJsonCodecDetail.h"
#include "render/PaletteDefinitions.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct SetSegmentPaletteCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.palette.set";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","paletteSource"],"properties":{"segmentKey":{"type":"string"},"paletteSource":{"type":"string"},"paletteParameters":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}})json";

    std::string segmentKey;
    std::string paletteSource;
    std::vector<RenderPaletteParameterConfig> paletteParameters;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = ControlJsonCodecSupport::requireStringField(json, "paletteSource",
                                                             "Field 'paletteSource' must be a string");
        if (!result.ok)
        {
            return result;
        }

        if (!json["paletteParameters"].isNull())
        {
            result = ControlJsonCodecSupport::requireArrayField(json, "paletteParameters",
                                                                "Field 'paletteParameters' must be an array");
            if (!result.ok)
            {
                return result;
            }
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static SetSegmentPaletteCommand fromJsonObject(const JsonObjectConst& json)
    {
        SetSegmentPaletteCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.paletteSource = paletteSourceFromJsonValue(json["paletteSource"]);

        JsonArrayConst paletteParametersJson = json["paletteParameters"].as<JsonArrayConst>();
        command.paletteParameters.reserve(paletteParametersJson.size());
        for (JsonVariantConst parameterValue : paletteParametersJson)
        {
            command.paletteParameters.push_back(RenderingManagerSerialization::Detail::parseRenderEffectParameterConfig(
                parameterValue.as<JsonObjectConst>()));
        }

        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED