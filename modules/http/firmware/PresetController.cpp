#include "modules/http/firmware/PresetController.h"

#include "modules/http/firmware/Common.h"

namespace lumalink::module::http
{

PresetController::PresetController(PresetValueStore& presetValueStore) : presetValueStore_(presetValueStore)
{
}

HandlerResult PresetController::listKeys(HttpRequestContext& context) const
{
    const std::string startsWith = context.uriView().queryView().get(std::string("prefix")).value_or(std::string{});
    const std::vector<std::string> responseView = presetValueStore_.keys(startsWith);
    return jsonResponse<std::vector<std::string>, PresetKeysSpec>(lumalink::http::core::HttpStatus::Ok(), responseView);
}

HandlerResult PresetController::getValue(HttpRequestContext& context, RouteParameters&& params) const
{
    const auto key = routeParam(params, "key");
    if (!key.has_value())
    {
        return problemResponse(key.error().first, key.error().second);
    }
    const std::string keyString = *key;

    if (const std::optional<std::string> error = PresetValueStore::validateKey(keyString); error.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", *error);
    }

    const std::optional<std::string> value = presetValueStore_.getValue(keyString);
    if (!value.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found", "Preset value was not found");
    }
    return jsonResponse<std::string, PresetValueSpec>(lumalink::http::core::HttpStatus::Ok(), *value);
}

HandlerResult PresetController::setValue(HttpRequestContext& context, RouteParameters&& params,
                                         JsonDocument&& body) const
{
    (void)context;
    const auto key = routeParam(params, "key");
    if (!key.has_value())
    {
        return problemResponse(key.error().first, key.error().second);
    }
    const std::string keyString = *key;

    if (const std::optional<std::string> error = PresetValueStore::validateKey(keyString); error.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", *error);
    }

    std::string value;
    serializeJson(body, value);
    if (value.size() > PresetValueStore::MaxValueBytes)
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Preset value exceeds maximum allowed size");
    }
    presetValueStore_.setValue(keyString, value);
    return jsonResponse<std::string, PresetKeySpec>(lumalink::http::core::HttpStatus::Ok(), keyString);
}

HandlerResult PresetController::removeValue(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const auto key = routeParam(params, "key");
    if (!key.has_value())
    {
        return problemResponse(key.error().first, key.error().second);
    }
    const std::string keyString = *key;

    if (const std::optional<std::string> error = PresetValueStore::validateKey(keyString); error.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", *error);
    }

    presetValueStore_.removeValue(keyString);
    return jsonResponse<std::string, PresetKeySpec>(lumalink::http::core::HttpStatus::Ok(), keyString);
}

bool PresetController::setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* openApi)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/presets",
            WithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return listKeys(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/presets/:key"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return getValue(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/presets/:key"),
            BodyWithParams{
                [this](HttpRequestContext& context, RouteParameters&& params, JsonDocument&& body) -> HandlerResult
                { return setValue(context, std::move(params), std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/presets/:key"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return removeValue(context, std::move(params)); }})
        .allowMethods("DELETE");

    if (openApi != nullptr)
    {
        openApi->addRoute(
            "/api/presets",
            [](openapi::RouteBuilder& builder)
            {
                builder.get()
                    .operationId("listPresetKeys")
                    .summary("List preset keys")
                    .description("Lists persisted preset keys, optionally filtered by the prefix query parameter.")
                    .parameter("prefix", "query", "string", false, "Optional key prefix filter.")
                    .jsonResponse<PresetKeysSpec>(lumalink::http::core::HttpStatus::Ok(), "Preset key list.");
            });

        openApi->addRoute(
            "/api/presets/{key}",
            [](openapi::RouteBuilder& builder)
            {
                builder.get()
                    .operationId("getPresetValue")
                    .summary("Get a preset value")
                    .description("Returns the stored preset payload for the provided key.")
                    .parameter("key", "path", "string", true, "Preset key.")
                    .jsonResponse<PresetValueSpec>(lumalink::http::core::HttpStatus::Ok(), "Stored preset value.")
                    .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::BadRequest(),
                                                       "Preset key was invalid.")
                    .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                       "Preset value was not found.");

                builder.put()
                    .operationId("setPresetValue")
                    .summary("Store a preset value")
                    .description("Stores the entire JSON request body as the value for the provided preset key.")
                    .parameter("key", "path", "string", true, "Preset key.")
                    .jsonRequestBody<ScalarValueSpec>()
                    .jsonResponse<PresetKeySpec>(lumalink::http::core::HttpStatus::Ok(), "Stored preset key.")
                    .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::BadRequest(),
                                                       "Preset key or value was invalid.")
                    .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::Conflict(),
                                                       "Preset value could not be persisted.");

                builder.del()
                    .operationId("removePresetValue")
                    .summary("Remove a preset value")
                    .description("Removes the stored preset payload for the provided preset key.")
                    .parameter("key", "path", "string", true, "Preset key.")
                    .jsonResponse<PresetKeySpec>(lumalink::http::core::HttpStatus::Ok(), "Removed preset key.")
                    .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::BadRequest(),
                                                       "Preset key was invalid.")
                    .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                       "Preset value was not found.");
            });
    }

    return true;
}

} // namespace lumalink::module::http