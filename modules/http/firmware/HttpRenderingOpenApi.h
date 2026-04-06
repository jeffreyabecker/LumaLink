#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace PicoLED
{

[[nodiscard]] bool registerRenderingOpenApiSchemas(IHttpOpenApiAccessor& accessor);

} // namespace PicoLED