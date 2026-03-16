#pragma once

#include <string>
#include <string_view>

#include "control/contracts/ControlJsonCodecSupport.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct RemoveOutputCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.output.remove";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["outputKey"],"properties":{"outputKey":{"type":"string"}}})json";

    std::string outputKey;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "outputKey", "Field 'outputKey' must be a string");
    }

    [[nodiscard]] static RemoveOutputCommand fromJsonObject(const JsonObjectConst& json)
    {
        RemoveOutputCommand command;
        command.outputKey = json["outputKey"] | "";
        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED