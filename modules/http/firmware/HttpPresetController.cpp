#include "modules/http/firmware/HttpPresetController.h"

#include "modules/http/firmware/HttpCommonSerialization.h"

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using RouteParameters = httpadv::v1::handlers::RouteParameters;
using JsonWithoutParams = HttpServerAdvanced::Json::InvocationWithoutParams;

using namespace HttpCommonSerialization;

[[nodiscard]] std::string queryValue(const HttpRequestContext& context, const std::string_view key)
{
    const std::optional<std::string> value = context.uriView().queryView().get(std::string(key));
    return value.value_or(std::string{});
}

} // namespace

HttpPresetController::HttpPresetController(const HttpPresetService& service) : service_(service)
{
}

HttpServerAdvanced::HandlerResult HttpPresetController::listKeys(std::string_view startsWith) const
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = service_.stateVersion();
    JsonArray keys = root["keys"].to<JsonArray>();
    for (const std::string& key : service_.keys(startsWith))
    {
        keys.add(key);
    }

    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpPresetController::getValue(std::string_view key) const
{
    if (const std::optional<std::string> error = service_.validateKey(key); error.has_value())
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request", *error);
    }

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = service_.stateVersion();
    root["key"] = std::string(key);
    const std::optional<std::string> value = service_.getValue(key);
    root["found"] = value.has_value();
    if (value.has_value())
    {
        root["value"] = *value;
    }
    else
    {
        root["value"].set(nullptr);
    }

    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpPresetController::setValue(JsonDocument&& body) const
{
    const std::string key = body["key"] | "";
    if (key.empty() || body["value"].isNull())
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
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

    const HttpPresetMutationResult result = service_.setValue(key, value);
    if (result.outcome == HttpPresetMutationOutcome::InvalidRequest)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Preset key or value is invalid");
    }

    if (result.outcome == HttpPresetMutationOutcome::Conflict)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                               "Preset value could not be persisted");
    }

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = result.stateVersion;
    root["key"] = result.key;
    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpPresetController::removeValue(std::string_view key) const
{
    const HttpPresetMutationResult result = service_.removeValue(key);
    if (result.outcome == HttpPresetMutationOutcome::InvalidRequest)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Preset key is invalid");
    }

    if (result.outcome == HttpPresetMutationOutcome::NotFound)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found", "Preset value was not found");
    }

    if (result.outcome == HttpPresetMutationOutcome::Conflict)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                               "Preset value could not be removed");
    }

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = result.stateVersion;
    root["key"] = result.key;
    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

bool HttpPresetController::registerRoutes(HttpServerConfig& httpConfig)
{
    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/presets/keys", [this](HttpRequestContext& context, RouteParameters&&)
                                            { return listKeys(queryValue(context, "startsWith")); })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/presets/value", [this](HttpRequestContext& context, RouteParameters&&)
                                            { return getValue(queryValue(context, "presetKey")); })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            "/api/presets/value",
            JsonWithoutParams([this](HttpRequestContext&, JsonDocument&& body) { return setValue(std::move(body)); }))
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/presets/value", [this](HttpRequestContext& context, RouteParameters&&)
                                            { return removeValue(queryValue(context, "key")); })
        .allowMethods("DELETE");

    return true;
}

bool HttpPresetController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    DynamicJsonDocument doc(512);
    JsonObject root = doc.to<JsonObject>();
    JsonObject paths = root.createNestedObject("paths");

    JsonObject keys = paths.createNestedObject("/api/presets/keys");
    JsonObject keysGet = keys.createNestedObject("get");
    keysGet["operationId"] = "getPresetKeys";
    keysGet["summary"] = "List preset keys.";

    JsonObject value = paths.createNestedObject("/api/presets/value");
    JsonObject valueGet = value.createNestedObject("get");
    valueGet["operationId"] = "getPresetValue";
    valueGet["summary"] = "Get a preset value by key.";

    String out;
    serializeJson(doc, out);
    accessor->registerRoute("/api/presets/keys", out.c_str());
    accessor->registerRoute("/api/presets/value", out.c_str());
    return true;
}

} // namespace PicoLED