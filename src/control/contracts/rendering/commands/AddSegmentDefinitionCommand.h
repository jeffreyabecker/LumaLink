#pragma once

#include <string_view>

#include "config/RenderingConfigs.h"
#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/rendering/RenderingJsonCodecDetail.h"
#include "control/contracts/rendering/schema/SegmentSchemas.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct AddSegmentDefinitionCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.add";
    static constexpr auto JsonSchema =
        ControlJsonCodecSupport::StaticSchemaString{
            R"json({"type":"object","required":["segment"],"properties":{"segment":)json"} +
        Schema::SegmentDefinitionConfigSchema + ControlJsonCodecSupport::StaticSchemaString{R"json(}})json"};

    SegmentDefinitionConfig segment;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireObjectField(json, "segment", "Field 'segment' must be a JSON object");
    }

    [[nodiscard]] static AddSegmentDefinitionCommand fromJsonObject(const JsonObjectConst& json)
    {
        AddSegmentDefinitionCommand command;
        command.segment =
            RenderingManagerSerialization::Detail::parseSegmentDefinitionConfig(json["segment"].as<JsonObjectConst>());
        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED