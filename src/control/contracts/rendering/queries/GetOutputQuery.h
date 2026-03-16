#pragma once

#include <string>
#include <string_view>

#include "control/contracts/ControlJsonCodecSupport.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct GetOutputQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.output";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["outputKey"],"properties":{"outputKey":{"type":"string"}}})json";

    std::string outputKey;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "outputKey", "Field 'outputKey' must be a string");
    }

    [[nodiscard]] static GetOutputQuery fromJsonObject(const JsonObjectConst& json)
    {
        GetOutputQuery query;
        query.outputKey = json["outputKey"] | "";
        return query;
    }
};

} // namespace RenderingControl

} // namespace PicoLED