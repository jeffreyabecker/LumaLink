#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "config/RenderingConfigs.h"
#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/rendering/RenderingJsonCodecDetail.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct SetSegmentEffectStagesCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect-stages.set";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","effectStages"],"properties":{"segmentKey":{"type":"string"},"effectStages":{"type":"array","items":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}}})json";

    std::string segmentKey;
    std::vector<RenderEffectStageConfig> effectStages;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        return ControlJsonCodecSupport::requireArrayField(json, "effectStages",
                                                          "Field 'effectStages' must be an array");
    }

    [[nodiscard]] static SetSegmentEffectStagesCommand fromJsonObject(const JsonObjectConst& json)
    {
        SetSegmentEffectStagesCommand command;
        command.segmentKey = json["segmentKey"] | "";

        JsonArrayConst effectStagesJson = json["effectStages"].as<JsonArrayConst>();
        command.effectStages.reserve(effectStagesJson.size());
        for (JsonVariantConst stageValue : effectStagesJson)
        {
            command.effectStages.push_back(
                RenderingManagerSerialization::Detail::parseRenderEffectStageConfig(stageValue.as<JsonObjectConst>()));
        }

        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED