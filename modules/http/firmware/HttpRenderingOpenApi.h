#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace LumaLink
{

[[nodiscard]] bool registerRenderingOpenApiSchemas(IHttpOpenApiAccessor& accessor);

} // namespace LumaLink