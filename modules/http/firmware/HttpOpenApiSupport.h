#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"

#include <string_view>

#include <ArduinoJson.h>

namespace LumaLink::HttpOpenApiSupport
{

void addJsonRequestBody(JsonObject operation, std::string_view schemaName, bool required = true);
void addJsonResponse(JsonObject operation, std::string_view statusCode, std::string_view description,
                     std::string_view schemaName);
void addProblemResponse(JsonObject operation, std::string_view statusCode, std::string_view description);

[[nodiscard]] bool registerSchemaComponents(IHttpOpenApiAccessor& accessor, const char* schemasJson);
[[nodiscard]] bool registerCommonSchemas(IHttpOpenApiAccessor& accessor);

} // namespace LumaLink::HttpOpenApiSupport