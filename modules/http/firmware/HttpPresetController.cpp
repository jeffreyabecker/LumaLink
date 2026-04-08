#include "modules/http/firmware/HttpPresetController.h"

#include "modules/http/firmware/HttpCommonSerialization.h"
#include "modules/http/firmware/HttpOpenApiSupport.h"
#include "modules/http/firmware/HttpPresetJsonSpecs.h"

namespace lumalink
{

namespace
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using RouteParameters = lumalink::http::handlers::RouteParameters;
using GetWithParams = lumalink::http::handlers::GetRequest::Invocation;
using JsonWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;

using namespace http_common_serialization;

constexpr const char* PresetSchemasJson = R"json({
    "PresetKeysResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "keys"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "keys": {"type": "array", "items": {"type": "string"}}}},
    "PresetValueResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "key", "found", "value"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "key": {"type": "string"}, "found": {"type": "boolean"}, "value": {"oneOf": [{"type": "string"}, {"type": "null"}]}}},
    "PresetMutationRequest": {"type": "object", "required": ["key", "value"], "properties": {"key": {"type": "string"}, "value": {"$ref": "#/components/schemas/ScalarValue"}}},
    "PresetMutationResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "key"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "key": {"type": "string"}}}
})json";

[[nodiscard]] bool registerPresetOpenApiSchemas(IHttpOpenApiAccessor& accessor)
{
    return http_openapi_support::registerCommonSchemas(accessor) &&
           http_openapi_support::registerSchemaComponents(accessor, PresetSchemasJson);
}

enum class HttpPresetMutationOutcome
{
    Ok,
    InvalidRequest,
    NotFound,
    Conflict,
};

struct HttpPresetMutationResult
{
    HttpPresetMutationOutcome outcome = HttpPresetMutationOutcome::Conflict;
    uint32_t stateVersion = 0;
    std::string key{};
};

[[nodiscard]] std::string queryValue(const HttpRequestContext& context, const std::string_view key)
{
    const std::optional<std::string> value = context.uriView().queryView().get(std::string(key));
    return value.value_or(std::string{});
}

[[nodiscard]] HttpPresetMutationResult setPresetValue(PresetValueStore& presetValueStore, std::string_view key,
                                                      std::string_view value)
{
    if (PresetValueStore::validateKey(key).has_value() || value.size() > PresetValueStore::MaxValueBytes)
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::InvalidRequest, presetValueStore.stateVersion(),
                                        std::string(key)};
    }

    if (!presetValueStore.setValue(key, value))
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::Conflict, presetValueStore.stateVersion(),
                                        std::string(key)};
    }

    return HttpPresetMutationResult{HttpPresetMutationOutcome::Ok, presetValueStore.stateVersion(), std::string(key)};
}

[[nodiscard]] HttpPresetMutationResult removePresetValue(PresetValueStore& presetValueStore, std::string_view key)
{
    if (PresetValueStore::validateKey(key).has_value())
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::InvalidRequest, presetValueStore.stateVersion(),
                                        std::string(key)};
    }

    if (!presetValueStore.getValue(key).has_value())
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::NotFound, presetValueStore.stateVersion(),
                                        std::string(key)};
    }

    if (!presetValueStore.removeValue(key))
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::Conflict, presetValueStore.stateVersion(),
                                        std::string(key)};
    }

    return HttpPresetMutationResult{HttpPresetMutationOutcome::Ok, presetValueStore.stateVersion(), std::string(key)};
}

} // namespace

HttpPresetController::HttpPresetController(PresetValueStore& presetValueStore) : presetValueStore_(presetValueStore)
{
}

lumalink::http::handlers::HandlerResult HttpPresetController::listKeys(std::string_view startsWith) const
{
    const http_preset_json::PresetKeysResponse responseView{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = presetValueStore_.stateVersion(),
        .keys = presetValueStore_.keys(startsWith),
    };

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_preset_json::PresetKeysResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset key list response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpPresetController::getValue(std::string_view key) const
{
    if (const std::optional<std::string> error = PresetValueStore::validateKey(key); error.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", *error);
    }

    const std::optional<std::string> value = presetValueStore_.getValue(key);
    const http_preset_json::PresetValueResponse responseView{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = presetValueStore_.stateVersion(),
        .key = std::string(key),
        .found = value.has_value(),
        .value = value,
    };

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_preset_json::PresetValueResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset value response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpPresetController::setValue(JsonDocument&& body) const
{
    const std::string key = body["key"] | "";
    if (key.empty() || body["value"].isNull())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Fields 'key' and 'value' are required");
    }

    std::string value;
    if (body["value"].is<const char*>())
    {
        value = body["value"] | "";
    }
    else
    {
        serializeJson(body["value"], value);
    }

    const HttpPresetMutationResult result = setPresetValue(presetValueStore_, key, value);
    if (result.outcome == HttpPresetMutationOutcome::InvalidRequest)
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Preset key or value is invalid");
    }

    if (result.outcome == HttpPresetMutationOutcome::Conflict)
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset value could not be persisted");
    }

    const http_preset_json::PresetMutationResponse responseView{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = result.stateVersion,
        .key = result.key,
    };

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_preset_json::PresetMutationResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset mutation response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpPresetController::removeValue(std::string_view key) const
{
    const HttpPresetMutationResult result = removePresetValue(presetValueStore_, key);
    if (result.outcome == HttpPresetMutationOutcome::InvalidRequest)
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Preset key is invalid");
    }

    if (result.outcome == HttpPresetMutationOutcome::NotFound)
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found", "Preset value was not found");
    }

    if (result.outcome == HttpPresetMutationOutcome::Conflict)
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset value could not be removed");
    }

    const http_preset_json::PresetMutationResponse responseView{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = result.stateVersion,
        .key = result.key,
    };

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_preset_json::PresetMutationResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset removal response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

bool HttpPresetController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/presets/keys", GetWithParams{[this](HttpRequestContext& context,
                                                      RouteParameters&&) -> lumalink::http::handlers::HandlerResult
                                               { return this->listKeys(queryValue(context, "startsWith")); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/presets/value", GetWithParams{[this](HttpRequestContext& context,
                                                       RouteParameters&&) -> lumalink::http::handlers::HandlerResult
                                                { return this->getValue(queryValue(context, "presetKey")); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/presets/value",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->setValue(std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/presets/value", GetWithParams{[this](HttpRequestContext& context,
                                                       RouteParameters&&) -> lumalink::http::handlers::HandlerResult
                                                { return this->removeValue(queryValue(context, "key")); }})
        .allowMethods("DELETE");

    return true;
}

bool HttpPresetController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    const bool schemasOk = registerPresetOpenApiSchemas(*accessor);

    JsonDocument keysDoc;
    JsonObject keysRoot = keysDoc.to<JsonObject>();
    JsonObject keysGet = keysRoot["get"].to<JsonObject>();
    keysGet["operationId"] = "getPresetKeys";
    keysGet["summary"] = "List preset keys.";
    JsonArray keysParameters = keysGet["parameters"].to<JsonArray>();
    JsonObject startsWithParam = keysParameters.add<JsonObject>();
    startsWithParam["name"] = "startsWith";
    startsWithParam["in"] = "query";
    startsWithParam["required"] = false;
    startsWithParam["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(keysGet, "200", "Preset key list.", "PresetKeysResponse");

    JsonDocument valueDoc;
    JsonObject valueRoot = valueDoc.to<JsonObject>();
    JsonObject valueGet = valueRoot["get"].to<JsonObject>();
    valueGet["operationId"] = "getPresetValue";
    valueGet["summary"] = "Get a preset value by key.";
    JsonArray valueGetParameters = valueGet["parameters"].to<JsonArray>();
    JsonObject presetKeyParam = valueGetParameters.add<JsonObject>();
    presetKeyParam["name"] = "presetKey";
    presetKeyParam["in"] = "query";
    presetKeyParam["required"] = true;
    presetKeyParam["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(valueGet, "200", "Preset lookup response.", "PresetValueResponse");
    http_openapi_support::addProblemResponse(valueGet, "400", "Invalid preset lookup request.");

    JsonObject valuePut = valueRoot["put"].to<JsonObject>();
    valuePut["operationId"] = "setPresetValue";
    valuePut["summary"] = "Set a preset value by key.";
    http_openapi_support::addJsonRequestBody(valuePut, "PresetMutationRequest");
    http_openapi_support::addJsonResponse(valuePut, "200", "Preset mutation response.", "PresetMutationResponse");
    http_openapi_support::addProblemResponse(valuePut, "400", "Invalid preset mutation request.");
    http_openapi_support::addProblemResponse(valuePut, "409", "Preset mutation conflict.");

    JsonObject valueDelete = valueRoot["delete"].to<JsonObject>();
    valueDelete["operationId"] = "removePresetValue";
    valueDelete["summary"] = "Remove a preset value by key.";
    JsonArray valueDeleteParameters = valueDelete["parameters"].to<JsonArray>();
    JsonObject deleteKeyParam = valueDeleteParameters.add<JsonObject>();
    deleteKeyParam["name"] = "key";
    deleteKeyParam["in"] = "query";
    deleteKeyParam["required"] = true;
    deleteKeyParam["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(valueDelete, "200", "Preset removal response.", "PresetMutationResponse");
    http_openapi_support::addProblemResponse(valueDelete, "400", "Invalid preset removal request.");
    http_openapi_support::addProblemResponse(valueDelete, "404", "Preset value not found.");
    http_openapi_support::addProblemResponse(valueDelete, "409", "Preset removal conflict.");

    const bool keysOk = accessor->registerRoute("/api/presets/keys", keysDoc);
    const bool valueOk = accessor->registerRoute("/api/presets/value", valueDoc);
    return schemasOk && keysOk && valueOk;
}

} // namespace lumalink