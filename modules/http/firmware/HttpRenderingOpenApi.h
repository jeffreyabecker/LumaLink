#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
{

[[nodiscard]] bool registerRenderingOpenApiSchemas(IHttpOpenApiAccessor& accessor);

} // namespace lumalink