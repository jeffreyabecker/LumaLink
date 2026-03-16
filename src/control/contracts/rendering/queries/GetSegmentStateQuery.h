#pragma once

#include <string>
#include <string_view>

#include "control/contracts/ControlJsonCodecSupport.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct GetSegmentStateQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.segment.state";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";

    std::string segmentKey;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    }

    [[nodiscard]] static GetSegmentStateQuery fromJsonObject(const JsonObjectConst& json)
    {
        GetSegmentStateQuery query;
        query.segmentKey = json["segmentKey"] | "";
        return query;
    }
};

} // namespace RenderingControl

} // namespace PicoLED