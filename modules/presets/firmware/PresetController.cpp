#include "modules/presets/firmware/PresetController.h"

#include "modules/http/firmware/HttpBuild.h"
#include "modules/http/firmware/Common.h"

namespace lumalink::module::http
{

namespace
{

constexpr const char* PresetKeysComponentName = "PresetKeys";
constexpr const char* PresetKeyComponentName = "PresetKey";

lumalink::json::expected_void validatePresetKeySpec(const std::string_view key)
{
    JsonDocument document;
    return lumalink::json::serialize<PresetKeySpec>(std::string(key), document);
}

} // namespace

PresetController::PresetController(PresetValueStore& presetValueStore) : presetValueStore_(presetValueStore)
{
}

HandlerResult PresetController::listKeys(HttpRequestContext& context) const
{
    const std::string startsWith = context.uriView().queryView().get(std::string("prefix")).value_or(std::string{});
    const std::vector<std::string> responseView = presetValueStore_.keys(startsWith);
    return jsonResponse<std::vector<std::string>, PresetKeysSpec>(HttpStatus::Ok(), responseView);
}

HandlerResult PresetController::getValue(HttpRequestContext& context, RouteParameters&& params) const
{
    const auto key = routeParam(params, "key");
    if (!key.has_value())
    {
        return problemResponse(key.error().first, key.error().second);
    }
    const std::string keyString = *key;

    const auto validation = validatePresetKeySpec(keyString);
    if (!validation.has_value())
    {
        return parserErrorResponse(validation.error(), "Preset key was invalid");
    }

    const std::optional<std::vector<uint8_t>> value = presetValueStore_.getValue(keyString);

    if (!value.has_value())
    {
        return problemResponse(HttpStatus::NotFound(), "not_found", "Preset value was not found");
    }

    JsonDocument response;
    deserializeMsgPack(response, value->data(), value->size());
    return jsonResponse(HttpStatus::Ok(), std::move(response));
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

    const auto validation = validatePresetKeySpec(keyString);
    if (!validation.has_value())
    {
        return parserErrorResponse(validation.error(), "Preset key was invalid");
    }

    const std::size_t valueSize = measureMsgPack(body);
    if (valueSize > PresetValueStore::MaxValueBytes)
    {
        return problemResponse(HttpStatus::BadRequest(), "invalid_request",
                               "Preset value exceeds maximum allowed size");
    }

    std::vector<uint8_t> value(valueSize);
    const std::size_t bytesWritten = serializeMsgPack(body, value.data(), value.size());
    if (bytesWritten != value.size())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Preset value could not be persisted.");
    }

    if (!presetValueStore_.setValue(keyString, value))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Preset value could not be persisted.");
    }

    return jsonResponse<std::string, PresetKeySpec>(HttpStatus::Ok(), keyString);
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

    const auto validation = validatePresetKeySpec(keyString);
    if (!validation.has_value())
    {
        return parserErrorResponse(validation.error(), "Preset key was invalid");
    }

    if (!presetValueStore_.getValue(keyString).has_value())
    {
        return problemResponse(HttpStatus::NotFound(), "not_found", "Preset value was not found");
    }

    if (!presetValueStore_.removeValue(keyString))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Preset value could not be removed.");
    }

    return jsonResponse<std::string, PresetKeySpec>(HttpStatus::Ok(), keyString);
}

bool PresetController::setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* accessor)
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

    if constexpr (HttpOpenApiEnabled)
    {
        if (accessor == nullptr)
        {
            return true;
        }

        if (!accessor->registerSchemaComponent<PresetKeysSpec>(PresetKeysComponentName) ||
            !accessor->registerSchemaComponent<PresetKeySpec>(PresetKeyComponentName))
        {
            return false;
        }

        accessor->addRoute(
            "/api/presets",
            [](openapi::RouteBuilder& builder)
            {
                builder.get()
                    .operationId("listPresetKeys")
                    .summary("List preset keys")
                    .description("Lists persisted preset keys, optionally filtered by the prefix query parameter.")
                    .parameter("prefix", "query", "string", false, "Optional key prefix filter.")
                    .jsonComponentResponse(HttpStatus::Ok(), PresetKeysComponentName, "Preset key list.");
            });

        accessor->addRoute(
            "/api/presets/{key}",
            [](openapi::RouteBuilder& builder)
            {
                auto operation = builder.get()
                                     .operationId("getPresetValue")
                                     .summary("Get a preset value")
                                     .description("Returns the stored preset payload for the provided key.")
                                     .parameter("key", "path", "string", true, "Preset key.");

                JsonDocument responseSchemaDocument;
                JsonObject responseSchema = responseSchemaDocument.to<JsonObject>();
                responseSchema["type"] = "object";

                static_cast<lumalink::http::openapi::OperationBuilder&>(operation).jsonResponse(
                    HttpStatus::Ok(), "Stored preset value.", responseSchema);

                operation.jsonResponse<ProblemResponseSpec>(HttpStatus::BadRequest(), "Preset key was invalid.")
                    .jsonResponse<ProblemResponseSpec>(HttpStatus::NotFound(), "Preset value was not found.");

                auto putOperation = builder.put()
                                        .operationId("setPresetValue")
                                        .summary("Store a preset value")
                                        .description(
                                            "Stores the entire JSON request body as the value for the provided preset key.")
                                        .parameter("key", "path", "string", true, "Preset key.");

                JsonDocument requestSchemaDocument;
                JsonObject requestSchema = requestSchemaDocument.to<JsonObject>();
                requestSchema["type"] = "object";

                static_cast<lumalink::http::openapi::OperationBuilder&>(putOperation).jsonRequestBody(requestSchema);

                putOperation
                    .jsonComponentResponse(HttpStatus::Ok(), PresetKeyComponentName, "Stored preset key.")
                    .jsonResponse<ProblemResponseSpec>(HttpStatus::BadRequest(), "Preset key or value was invalid.")
                    .jsonResponse<ProblemResponseSpec>(HttpStatus::Conflict(), "Preset value could not be persisted.");

                builder.del()
                    .operationId("removePresetValue")
                    .summary("Remove a preset value")
                    .description("Removes the stored preset payload for the provided preset key.")
                    .parameter("key", "path", "string", true, "Preset key.")
                    .jsonComponentResponse(HttpStatus::Ok(), PresetKeyComponentName, "Removed preset key.")
                    .jsonResponse<ProblemResponseSpec>(HttpStatus::BadRequest(), "Preset key was invalid.")
                    .jsonResponse<ProblemResponseSpec>(HttpStatus::NotFound(), "Preset value was not found.")
                    .jsonResponse<ProblemResponseSpec>(HttpStatus::Conflict(), "Preset value could not be removed.");
            });
    }

    return true;
}

} // namespace lumalink::module::http