#include "modules/http/firmware/SceneController.h"

#include "modules/http/firmware/Common.h"

namespace lumalink::module::http
{

namespace
{

using GetWithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
using GetWithParams = lumalink::http::handlers::GetRequest::Invocation;
using JsonWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;

[[nodiscard]] std::string queryValue(const HttpRequestContext& context, const std::string_view key)
{
    const std::optional<std::string> value = context.uriView().queryView().get(std::string(key));
    return value.value_or(std::string{});
}

[[nodiscard]] HandlerResult sceneApplyMutationResponse(const SceneApplyMutationResult& result)
{
    switch (result.outcome)
    {
        case SceneApplyMutationOutcome::Applied:
            return mutationResponse("applied");
        case SceneApplyMutationOutcome::NoChange:
            return mutationResponse("noChange");
        case SceneApplyMutationOutcome::InvalidRequest:
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                                   "Scene apply request was invalid");
        case SceneApplyMutationOutcome::NotFound:
            return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                                   "Scene definition or target segment was not found");
        case SceneApplyMutationOutcome::Conflict:
            return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                                   "Scene apply request could not be applied");
    }

    return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                           "Scene apply request could not be applied");
}

[[nodiscard]] bool validateSceneApplyRequest(const SceneApplyRequest& request, std::string& error)
{
    if (request.sceneId.empty())
    {
        error = "Field 'sceneId' is required";
        return false;
    }

    if (request.segmentKeys.empty())
    {
        error = "Field 'segmentKeys' must be a non-empty array";
        return false;
    }

    for (const std::string& segmentKey : request.segmentKeys)
    {
        if (segmentKey.empty())
        {
            error = "Field 'segmentKeys' must not contain empty keys";
            return false;
        }
    }

    for (const SceneAbstractParameterInput& parameter : request.abstractParameters)
    {
        if (parameter.id.empty())
        {
            error = "Each abstract parameter must contain 'id' and 'value'";
            return false;
        }
    }

    return true;
}

[[nodiscard]] bool validateHomepageSceneIds(const std::vector<std::string>& sceneIds, std::string& error)
{
    for (const std::string& sceneId : sceneIds)
    {
        if (sceneId.empty())
        {
            error = "Field 'sceneIds' must not contain empty ids";
            return false;
        }
    }

    return true;
}

} // namespace

SceneController::SceneController(SceneManager& sceneManager, const SceneApplicationService& sceneApplicationService)
    : sceneManager_(sceneManager), sceneApplicationService_(sceneApplicationService)
{
}

HandlerResult SceneController::listScenes(HttpRequestContext& context) const
{
    (void)context;
    const std::vector<SceneDefinitionRecord> responseView = sceneManager_.scenes();

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneLibrarySpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene library response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::getScene(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)params;
    const std::string sceneId = queryValue(context, "sceneId");
    if (sceneId.empty())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Query parameter 'sceneId' is required");
    }

    const std::optional<SceneDefinitionRecord> record = sceneManager_.findScene(sceneId);
    if (!record.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Scene definition was not found");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneDefinitionDocumentSpec>(*record, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene definition response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::listBuiltInLookups(HttpRequestContext& context) const
{
    (void)context;
    std::vector<SceneBuiltInLookupDefinition> responseView;
    const std::span<const SceneBuiltInLookupDefinition> builtInLookups = SceneManager::builtInLookups();
    responseView.assign(builtInLookups.begin(), builtInLookups.end());

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneBuiltInLookupListSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene lookup response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::applyScene(HttpRequestContext& context, JsonDocument&& body) const
{
    (void)context;
    const auto decoded =
        lumalink::json::deserialize<SceneApplyRequest, SceneApplyRequestSpec>(body.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        return parserErrorResponse(decoded.error());
    }

    SceneApplyRequest request = *decoded;
    std::string error;
    if (!validateSceneApplyRequest(request, error))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    return sceneApplyMutationResponse(sceneApplicationService_.applyScene(request));
}

HandlerResult SceneController::upsertScene(HttpRequestContext& context, JsonDocument&& body) const
{
    (void)context;
    SceneDefinitionRecord record;
    if (!SceneManager::parseSceneDocument(body, record))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Request body must be a valid scene-definition document");
    }

    if (!sceneManager_.upsertScene(std::move(record)))
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene definition could not be persisted");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneIdSpec>(record.id, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene mutation response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::removeScene(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)params;
    const std::string sceneId = queryValue(context, "sceneId");
    if (sceneId.empty())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Query parameter 'sceneId' is required");
    }

    if (!sceneManager_.findScene(sceneId).has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Scene definition was not found");
    }

    if (!sceneManager_.removeScene(sceneId))
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene definition could not be removed");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneIdSpec>(std::string(sceneId), response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene removal response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::getHomepageSceneIds(HttpRequestContext& context) const
{
    (void)context;
    std::vector<std::string> responseView;
    const std::span<const std::string> sceneIds = sceneManager_.homepageSceneIds();
    responseView.assign(sceneIds.begin(), sceneIds.end());

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<HomepageSceneCurationSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Homepage scene curation response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::setHomepageSceneIds(HttpRequestContext& context, JsonDocument&& body) const
{
    const auto decoded = lumalink::json::deserialize<HomepageSceneCurationRequest, HomepageSceneCurationRequestSpec>(
        body.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        return parserErrorResponse(decoded.error());
    }

    std::vector<std::string> sceneIds = decoded->sceneIds;
    std::string error;
    if (!validateHomepageSceneIds(sceneIds, error))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    if (!sceneManager_.setHomepageSceneIds(std::move(sceneIds)))
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Homepage scene curation could not be persisted");
    }

    return getHomepageSceneIds(context);
}

bool SceneController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/scenes/library",
            GetWithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return listScenes(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/scenes/library/item",
            GetWithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                          { return getScene(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>("/api/scenes/lookups",
                                                  GetWithoutParams{[this](HttpRequestContext& context) -> HandlerResult
                                                                   { return listBuiltInLookups(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/scenes/apply",
            JsonWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return applyScene(context, std::move(body)); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/scenes/library/item",
            JsonWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return upsertScene(context, std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/scenes/library/item",
            GetWithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                          { return removeScene(context, std::move(params)); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>("/api/scenes/curation/homepage",
                                                  GetWithoutParams{[this](HttpRequestContext& context) -> HandlerResult
                                                                   { return getHomepageSceneIds(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/scenes/curation/homepage",
            JsonWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return setHomepageSceneIds(context, std::move(body)); }})
        .allowMethods("PUT");

    return true;
}

bool SceneController::registerOpenApi(openapi::OpenApiBuilder* accessor) const
{
    (void)accessor;
    return true;
}

} // namespace lumalink::module::http