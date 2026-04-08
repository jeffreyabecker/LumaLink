#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
{

[[nodiscard]] bool registerRenderingOpenApiSchemas(http::openapi::OpenApiBuilder& accessor);

} // namespace lumalink