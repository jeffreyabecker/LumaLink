#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "config/RenderingConfigs.h"
#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/rendering/RenderingJsonCodecDetail.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct SetSegmentEffectStageCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect-stage.set";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","stageIndex","effectStage"],"properties":{"segmentKey":{"type":"string"},"stageIndex":{"type":"integer","minimum":0},"effectStage":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}})json";

    std::string segmentKey;
    uint32_t stageIndex = 0;
    RenderEffectStageConfig effectStage;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = ControlJsonCodecSupport::requireUint32Field(json, "stageIndex",
                                                             "Field 'stageIndex' must be a non-negative integer");
        if (!result.ok)
        {
            return result;
        }

        return ControlJsonCodecSupport::requireObjectField(json, "effectStage",
                                                           "Field 'effectStage' must be a JSON object");
    }

    [[nodiscard]] static SetSegmentEffectStageCommand fromJsonObject(const JsonObjectConst& json)
    {
        SetSegmentEffectStageCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.stageIndex = json["stageIndex"] | 0U;
        command.effectStage = RenderingManagerSerialization::Detail::parseRenderEffectStageConfig(
            json["effectStage"].as<JsonObjectConst>());
        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED