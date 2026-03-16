#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "control/contracts/ControlJsonCodecSupport.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct RemoveSegmentEffectStageCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect-stage.remove";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","stageIndex"],"properties":{"segmentKey":{"type":"string"},"stageIndex":{"type":"integer","minimum":0}}})json";

    std::string segmentKey;
    uint32_t stageIndex = 0;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        return ControlJsonCodecSupport::requireUint32Field(json, "stageIndex",
                                                           "Field 'stageIndex' must be a non-negative integer");
    }

    [[nodiscard]] static RemoveSegmentEffectStageCommand fromJsonObject(const JsonObjectConst& json)
    {
        RemoveSegmentEffectStageCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.stageIndex = json["stageIndex"] | 0U;
        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED