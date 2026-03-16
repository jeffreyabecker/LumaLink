#pragma once

#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/rendering/schema/OutputSchemas.h"
#include "control/contracts/rendering/schema/SegmentSchemas.h"

namespace PicoLED
{

namespace RenderingControl::Schema
{

using ControlJsonCodecSupport::StaticSchemaString;

static constexpr auto OutputReadModelSchema =
    StaticSchemaString{
        R"json({"type":"object","required":["schemaVersion","stateVersion","output"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"output":)json"} +
    OutputConfigSchema + StaticSchemaString{R"json(}})json"};

static constexpr auto SegmentDefinitionReadModelSchema =
    StaticSchemaString{
        R"json({"type":"object","required":["schemaVersion","stateVersion","segment"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"segment":)json"} +
    SegmentDefinitionConfigSchema + StaticSchemaString{R"json(}})json"};

static constexpr auto SegmentRenderStateReadModelSchema =
    StaticSchemaString{
        R"json({"type":"object","required":["schemaVersion","stateVersion","segment"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"segment":)json"} +
    SegmentRenderStateConfigSchema + StaticSchemaString{R"json(}})json"};

} // namespace RenderingControl::Schema

} // namespace PicoLED