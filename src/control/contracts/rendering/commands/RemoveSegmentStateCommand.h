#pragma once

#include <string>
#include <string_view>

#include "control/contracts/ControlJsonCodecSupport.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct RemoveSegmentStateCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.state.remove";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";

    std::string segmentKey;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    }

    [[nodiscard]] static RemoveSegmentStateCommand fromJsonObject(const JsonObjectConst& json)
    {
        RemoveSegmentStateCommand command;
        command.segmentKey = json["segmentKey"] | "";
        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED