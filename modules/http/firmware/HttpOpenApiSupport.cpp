#include "LumaLinkBuild.h"
#include "modules/http/firmware/HttpOpenApiSupport.h"

#include <string>

namespace lumalink::http_openapi_support
{

namespace
{

constexpr const char* JsonContentType = "application/json";

constexpr const char* CommonSchemasJson = R"json({
    "ProblemResponse": {
        "type": "object",
        "required": ["code", "message"],
        "properties": {
            "code": {
                "type": "string"
            },
            "message": {
                "type": "string"
            }
        }
    },
    "AcceptedOutcome": {
        "type": "string",
        "const": "accepted"
    },
    "MutationOutcome": {
        "type": "string",
        "enum": ["created", "updated", "deleted", "applied", "discarded", "noChange"]
    },
    "ScalarValue": {
        "oneOf": [
            {
                "type": "string"
            },
            {
                "type": "integer"
            },
            {
                "type": "number"
            },
            {
                "type": "boolean"
            },
            {
                "type": "object",
                "additionalProperties": true
            },
            {
                "type": "array",
                "items": {}
            },
            {
                "type": "null"
            }
        ]
    },
    "NamedValue": {
        "type": "object",
        "required": ["id", "value"],
        "properties": {
            "id": {
                "type": "string"
            },
            "value": {
                "$ref": "#/components/schemas/ScalarValue"
            }
        }
    }
})json";

[[nodiscard]] std::string schemaRef(const std::string_view schemaName)
{
    return "#/components/schemas/" + std::string(schemaName);
}

[[nodiscard]] JsonObject ensureObjectMember(JsonObject parent, const char* key)
{
    return parent[key].is<JsonObject>() ? parent[key].as<JsonObject>() : parent[key].to<JsonObject>();
}

} // namespace

void addJsonRequestBody(JsonObject operation, const std::string_view schemaName, const bool required)
{
    JsonObject requestBody = ensureObjectMember(operation, "requestBody");
    requestBody["required"] = required;

    JsonObject content = ensureObjectMember(requestBody, "content");
    JsonObject mediaType = ensureObjectMember(content, JsonContentType);
    JsonObject schema = ensureObjectMember(mediaType, "schema");
    schema["$ref"] = schemaRef(schemaName);
}

void addJsonResponse(JsonObject operation, const std::string_view statusCode, const std::string_view description,
                     const std::string_view schemaName)
{
    JsonObject responses = ensureObjectMember(operation, "responses");
    JsonObject response = ensureObjectMember(responses, std::string(statusCode).c_str());
    response["description"] = std::string(description);

    JsonObject content = ensureObjectMember(response, "content");
    JsonObject mediaType = ensureObjectMember(content, JsonContentType);
    JsonObject schema = ensureObjectMember(mediaType, "schema");
    schema["$ref"] = schemaRef(schemaName);
}

void addProblemResponse(JsonObject operation, const std::string_view statusCode, const std::string_view description)
{
    addJsonResponse(operation, statusCode, description, "ProblemResponse");
}

#if !LUMALINK_ENABLE_HTTP_OPENAPI

bool registerSchemaComponents(http::openapi::OpenApiBuilder& accessor, const char* schemasJson)
{
    static_cast<void>(accessor);
    static_cast<void>(schemasJson);
    return true;
}

bool registerCommonSchemas(http::openapi::OpenApiBuilder& accessor)
{
    static_cast<void>(accessor);
    return true;
}

#else

bool registerSchemaComponents(http::openapi::OpenApiBuilder& accessor, const char* schemasJson)
{
    JsonDocument document;
    if (deserializeJson(document, schemasJson) != DeserializationError::Ok)
    {
        return false;
    }

    return accessor.registerComponent("schemas", document);
}

bool registerCommonSchemas(http::openapi::OpenApiBuilder& accessor)
{
    return registerSchemaComponents(accessor, CommonSchemasJson);
}

#endif

} // namespace lumalink::http_openapi_support