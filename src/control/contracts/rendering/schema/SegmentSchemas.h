#pragma once

#include "control/contracts/ControlJsonCodecSupport.h"

namespace PicoLED
{

namespace RenderingControl::Schema
{

using ControlJsonCodecSupport::StaticSchemaString;

static constexpr auto SegmentDefinitionConfigSchema = StaticSchemaString{
    R"json({"type":"object","required":["ttl","id","runs"],"properties":{"ttl":{"type":"string"},"id":{"type":"string"},"runs":{"type":"array","items":{"type":"object","required":["out","ps","pl"],"properties":{"out":{"type":"string"},"ps":{"type":"integer","minimum":0},"pl":{"type":"integer","minimum":0}}}}}})json"};

static constexpr auto SegmentRenderStateConfigSchema = StaticSchemaString{
    R"json({"type":"object","required":["seg","rm","pal","pp","stg"],"properties":{"seg":{"type":"string"},"rm":{"oneOf":[{"type":"integer","enum":[0,1,2]},{"type":"string","enum":["off","effect","external"]}]},"pal":{"type":"string"},"pp":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}},"stg":{"type":"array","items":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}}})json"};

} // namespace RenderingControl::Schema

} // namespace PicoLED