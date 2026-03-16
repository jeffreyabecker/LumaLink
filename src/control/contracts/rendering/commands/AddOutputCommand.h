#pragma once

#include <string_view>

#include "config/RenderingConfigs.h"
#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/rendering/RenderingJsonCodecDetail.h"
#include "control/contracts/rendering/schema/OutputSchemas.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct AddOutputCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.output.add";
    static constexpr auto JsonSchema =
        ControlJsonCodecSupport::StaticSchemaString{
            R"json({"type":"object","required":["output"],"properties":{"output":)json"} +
        Schema::OutputConfigSchema + ControlJsonCodecSupport::StaticSchemaString{R"json(}})json"};

    OutputConfig output;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireObjectField(json, "output", "Field 'output' must be a JSON object");
    }

    [[nodiscard]] static AddOutputCommand fromJsonObject(const JsonObjectConst& json)
    {
        AddOutputCommand command;
        command.output = RenderingManagerSerialization::Detail::parseOutputConfig(json["output"].as<JsonObjectConst>());
        return command;
    }
};

} // namespace RenderingControl

} // namespace PicoLED