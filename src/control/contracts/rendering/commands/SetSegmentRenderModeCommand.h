#pragma once

#include <string>
#include <string_view>

#include "config/RenderingConfigs.h"
#include "control/contracts/ControlJsonCodecSupport.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct SetSegmentRenderModeCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.render-mode.set";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","renderMode"],"properties":{"segmentKey":{"type":"string"},"renderMode":{"type":"string","enum":["off","effect","external"]}}})json";

    std::string segmentKey;
    std::string renderMode = std::string(SegmentRenderModeEffect);

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = ControlJsonCodecSupport::requireStringField(json, "renderMode", "Field 'renderMode' must be a string");
        if (!result.ok)
        {
            return result;
        }

        SegmentRenderMode parsedRenderMode = SegmentRenderMode::Effect;
        if (!tryParseSegmentRenderMode(json["renderMode"] | "", parsedRenderMode))
        {
            return ControlJsonCodecSupport::invalidPayload(
                "Field 'renderMode' must be one of off, effect, or external");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static SetSegmentRenderModeCommand fromJsonObject(const JsonObjectConst& json)
    {
        SetSegmentRenderModeCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.renderMode = json["renderMode"] | std::string(SegmentRenderModeEffect).c_str();
        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED