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

template <typename TValue, typename TSpec>
[[nodiscard]] std::optional<TValue> deserializeBody(const JsonVariantConst source)
{
    const auto decoded = lumalink::json::deserialize<TValue, TSpec>(source);
    if (!decoded.has_value())
    {
        return std::nullopt;
    }

    return *decoded;
}

constexpr const char* PresetSchemasJson = R"json({
    "PresetKeys": {"type": "array", "items": {"type": "string"}},
    "PresetValue": {"type": "string"},
    "PresetMutationRequest": {"type": "object", "required": ["key", "value"], "properties": {"key": {"type": "string"}, "value": {"$ref": "#/components/schemas/ScalarValue"}}},
    "PresetKey": {"type": "string"}
})json";

[[nodiscard]] bool registerPresetOpenApiSchemas(http::openapi::OpenApiBuilder& accessor)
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
    const std::vector<std::string> responseView = presetValueStore_.keys(startsWith);

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_preset_json::PresetKeysSpec>(responseView, response);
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
    if (!value.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found", "Preset value was not found");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_preset_json::PresetValueSpec>(*value, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset value response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpPresetController::setValue(JsonDocument&& body) const
{
    const auto request = deserializeBody<http_preset_json::PresetMutationRequest,
                                         http_preset_json::PresetMutationRequestSpec>(body.as<JsonVariantConst>());
    if (!request.has_value() || request->key.empty() || request->value.isNull())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Fields 'key' and 'value' are required");
    }

    std::string value;
    if (request->value.is<const char*>())
    {
        value = request->value | "";
    }
    else
    {
        serializeJson(request->value, value);
    }

    const HttpPresetMutationResult result = setPresetValue(presetValueStore_, request->key, value);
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

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_preset_json::PresetKeySpec>(result.key, response);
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

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_preset_json::PresetKeySpec>(result.key, response);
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

bool HttpPresetController::registerOpenApi(http::openapi::OpenApiBuilder* accessor) const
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
    http_openapi_support::addJsonResponse(keysGet, "200", "Preset key list.", "PresetKeys");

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
    http_openapi_support::addJsonResponse(valueGet, "200", "Preset lookup response.", "PresetValue");
    http_openapi_support::addProblemResponse(valueGet, "400", "Invalid preset lookup request.");
    http_openapi_support::addProblemResponse(valueGet, "404", "Preset value not found.");

    JsonObject valuePut = valueRoot["put"].to<JsonObject>();
    valuePut["operationId"] = "setPresetValue";
    valuePut["summary"] = "Set a preset value by key.";
    http_openapi_support::addJsonRequestBody(valuePut, "PresetMutationRequest");
    http_openapi_support::addJsonResponse(valuePut, "200", "Preset mutation response.", "PresetKey");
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
    http_openapi_support::addJsonResponse(valueDelete, "200", "Preset removal response.", "PresetKey");
    http_openapi_support::addProblemResponse(valueDelete, "400", "Invalid preset removal request.");
    http_openapi_support::addProblemResponse(valueDelete, "404", "Preset value not found.");
    http_openapi_support::addProblemResponse(valueDelete, "409", "Preset removal conflict.");

    const bool keysOk = accessor->registerRoute("/api/presets/keys", keysDoc);
    const bool valueOk = accessor->registerRoute("/api/presets/value", valueDoc);
    return schemasOk && keysOk && valueOk;
}

} // namespace lumalink