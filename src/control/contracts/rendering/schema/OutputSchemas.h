#pragma once

#include "control/contracts/ControlJsonCodecSupport.h"

namespace PicoLED
{

namespace RenderingControl::Schema
{

using ControlJsonCodecSupport::StaticSchemaString;

static constexpr auto OutputConfigSchema = StaticSchemaString{
    R"json({"oneOf":[{"type":"object","required":["id","en","tp","len","rev","inv","igm","gam","awl","ord","pcm","tim","idh","pio"],"properties":{"kd":{"type":"integer","enum":[0]},"id":{"type":"string"},"en":{"type":"boolean"},"tp":{"type":"string"},"len":{"type":"integer","minimum":0},"rev":{"type":"boolean"},"inv":{"type":"boolean"},"igm":{"type":"boolean"},"gam":{"type":"string"},"awl":{"type":"string"},"ord":{"type":"string"},"pcm":{"type":"string"},"tim":{"type":"object","required":["tah","tal","tbh","tbl","rst","cad"],"properties":{"tah":{"type":"integer","minimum":0},"tal":{"type":"integer","minimum":0},"tbh":{"type":"integer","minimum":0},"tbl":{"type":"integer","minimum":0},"rst":{"type":"integer","minimum":0},"cad":{"type":"integer","enum":[3,4]}}},"idh":{"type":"boolean"},"pin":{"type":"integer","minimum":0,"maximum":255},"pins":{"type":"array","minItems":2,"maxItems":2,"items":{"type":"integer","minimum":0,"maximum":255}},"pio":{"type":"integer","minimum":0,"maximum":255},"freq":{"type":"integer","minimum":0}}},{"type":"object","required":["id","en","drv","chan","px"],"properties":{"kd":{"type":"integer","enum":[1]},"id":{"type":"string"},"en":{"type":"boolean"},"drv":{"type":"string"},"prov":{"type":"string"},"chan":{"type":"object","properties":{"r":{"type":"integer","minimum":0,"maximum":255},"g":{"type":"integer","minimum":0,"maximum":255},"b":{"type":"integer","minimum":0,"maximum":255},"w":{"type":"integer","minimum":0,"maximum":255},"c":{"type":"integer","minimum":0,"maximum":255}},"additionalProperties":false},"px":{"type":"boolean"}}}]})json"};

} // namespace RenderingControl::Schema

} // namespace PicoLED