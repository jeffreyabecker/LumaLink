#include "modules/http/firmware/PresetController.h"

#include "modules/http/firmware/Common.h"

namespace lumalink::module::http
{

namespace
{

using GetWithParams = lumalink::http::handlers::GetRequest::Invocation;
using JsonWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;

enum class PresetMutationOutcome
{
    Ok,
    InvalidRequest,
    NotFound,
    Conflict,
};

struct PresetMutationResult
{
    PresetMutationOutcome outcome = PresetMutationOutcome::Conflict;
    uint32_t stateVersion = 0;
    std::string key{};
};

[[nodiscard]] std::string queryValue(const HttpRequestContext& context, const std::string_view key)
{
    const std::optional<std::string> value = context.uriView().queryView().get(std::string(key));
    return value.value_or(std::string{});
}

[[nodiscard]] PresetMutationResult setPresetValue(PresetValueStore& presetValueStore, std::string_view key,
                                                  std::string_view value)
{
    if (PresetValueStore::validateKey(key).has_value() || value.size() > PresetValueStore::MaxValueBytes)
    {
        return PresetMutationResult{PresetMutationOutcome::InvalidRequest, presetValueStore.stateVersion(),
                                    std::string(key)};
    }

    if (!presetValueStore.setValue(key, value))
    {
        return PresetMutationResult{PresetMutationOutcome::Conflict, presetValueStore.stateVersion(), std::string(key)};
    }

    return PresetMutationResult{PresetMutationOutcome::Ok, presetValueStore.stateVersion(), std::string(key)};
}

[[nodiscard]] PresetMutationResult removePresetValue(PresetValueStore& presetValueStore, std::string_view key)
{
    if (PresetValueStore::validateKey(key).has_value())
    {
        return PresetMutationResult{PresetMutationOutcome::InvalidRequest, presetValueStore.stateVersion(),
                                    std::string(key)};
    }

    if (!presetValueStore.getValue(key).has_value())
    {
        return PresetMutationResult{PresetMutationOutcome::NotFound, presetValueStore.stateVersion(), std::string(key)};
    }

    if (!presetValueStore.removeValue(key))
    {
        return PresetMutationResult{PresetMutationOutcome::Conflict, presetValueStore.stateVersion(), std::string(key)};
    }

    return PresetMutationResult{PresetMutationOutcome::Ok, presetValueStore.stateVersion(), std::string(key)};
}

} // namespace

PresetController::PresetController(PresetValueStore& presetValueStore) : presetValueStore_(presetValueStore)
{
}

HandlerResult PresetController::listKeys(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)params;
    const std::string startsWith = queryValue(context, "startsWith");
    const std::vector<std::string> responseView = presetValueStore_.keys(startsWith);

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<PresetKeysSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset key list response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult PresetController::getValue(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)params;
    const std::string key = queryValue(context, "presetKey");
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
    const auto encoded = lumalink::json::serialize<PresetValueSpec>(*value, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset value response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult PresetController::setValue(HttpRequestContext& context, JsonDocument&& body) const
{
    (void)context;
    const auto request =
        lumalink::json::deserialize<PresetMutationRequest, PresetMutationRequestSpec>(body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return parserErrorResponse(request.error());
    }

    if (request->key.empty() || request->value.isNull())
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

    const PresetMutationResult result = setPresetValue(presetValueStore_, request->key, value);
    if (result.outcome == PresetMutationOutcome::InvalidRequest)
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Preset key or value is invalid");
    }

    if (result.outcome == PresetMutationOutcome::Conflict)
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset value could not be persisted");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<PresetKeySpec>(result.key, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset mutation response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult PresetController::removeValue(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)params;
    const std::string key = queryValue(context, "key");
    const PresetMutationResult result = removePresetValue(presetValueStore_, key);
    if (result.outcome == PresetMutationOutcome::InvalidRequest)
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Preset key is invalid");
    }

    if (result.outcome == PresetMutationOutcome::NotFound)
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found", "Preset value was not found");
    }

    if (result.outcome == PresetMutationOutcome::Conflict)
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset value could not be removed");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<PresetKeySpec>(result.key, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Preset removal response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

bool PresetController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/presets/keys",
            GetWithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                          { return listKeys(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/presets/value",
            GetWithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                          { return getValue(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/presets/value",
            JsonWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return setValue(context, std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/presets/value",
            GetWithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                          { return removeValue(context, std::move(params)); }})
        .allowMethods("DELETE");

    return true;
}

bool PresetController::registerOpenApi(openapi::OpenApiBuilder* accessor) const
{
    (void)accessor;
    return true;
}

} // namespace lumalink::module::http