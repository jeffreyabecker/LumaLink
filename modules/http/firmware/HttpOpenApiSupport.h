#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"

#include <string_view>

#include <ArduinoJson.h>

namespace PicoLED::HttpOpenApiSupport
{

void addJsonRequestBody(JsonObject operation, std::string_view schemaName, bool required = true);
void addJsonResponse(JsonObject operation, std::string_view statusCode, std::string_view description,
                     std::string_view schemaName);
void addProblemResponse(JsonObject operation, std::string_view statusCode, std::string_view description);

[[nodiscard]] bool registerCommonSchemas(IHttpOpenApiAccessor& accessor);
[[nodiscard]] bool registerCatalogSchemas(IHttpOpenApiAccessor& accessor);
[[nodiscard]] bool registerPresetSchemas(IHttpOpenApiAccessor& accessor);
[[nodiscard]] bool registerSceneSchemas(IHttpOpenApiAccessor& accessor);
[[nodiscard]] bool registerSystemSchemas(IHttpOpenApiAccessor& accessor);
[[nodiscard]] bool registerRenderingSchemas(IHttpOpenApiAccessor& accessor);

} // namespace PicoLED::HttpOpenApiSupport