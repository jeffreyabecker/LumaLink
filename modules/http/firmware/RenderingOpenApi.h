#pragma once

#include "modules/http/firmware/OpenApiAccessor.h"

namespace lumalink::module::http
{

[[nodiscard]] bool registerRenderingOpenApiSchemas(openapi::OpenApiBuilder& accessor);

} // namespace lumalink::module::http