#include "modules/http/firmware/HttpSceneController.h"

#include "modules/http/firmware/HttpCommon.h"

namespace lumalink
{

namespace
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using RouteParameters = lumalink::http::handlers::RouteParameters;
using GetWithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
using GetWithParams = lumalink::http::handlers::GetRequest::Invocation;
using JsonWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;

[[nodiscard]] bool registerSceneOpenApiSchemas(http::openapi::ModuleOpenApiBuilder& accessor)
{
    (void)accessor;
    return true;
}

[[nodiscard]] std::string queryValue(const HttpRequestContext& context, const std::string_view key)
{
    const std::optional<std::string> value = context.uriView().queryView().get(std::string(key));
    return value.value_or(std::string{});
}

[[nodiscard]] lumalink::http::handlers::HandlerResult sceneApplyMutationResponse(const SceneApplyMutationResult& result)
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

HttpSceneController::HttpSceneController(SceneManager& sceneManager,
                                         const SceneApplicationService& sceneApplicationService)
    : sceneManager_(sceneManager), sceneApplicationService_(sceneApplicationService)
{
}

lumalink::http::handlers::HandlerResult HttpSceneController::listScenes() const
{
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

lumalink::http::handlers::HandlerResult HttpSceneController::getScene(const std::string_view sceneId) const
{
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

lumalink::http::handlers::HandlerResult HttpSceneController::listBuiltInLookups() const
{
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

lumalink::http::handlers::HandlerResult HttpSceneController::applyScene(JsonDocument&& body) const
{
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

lumalink::http::handlers::HandlerResult HttpSceneController::upsertScene(JsonDocument&& body) const
{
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

lumalink::http::handlers::HandlerResult HttpSceneController::removeScene(const std::string_view sceneId) const
{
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

lumalink::http::handlers::HandlerResult HttpSceneController::getHomepageSceneIds() const
{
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

lumalink::http::handlers::HandlerResult HttpSceneController::setHomepageSceneIds(JsonDocument&& body) const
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

    return getHomepageSceneIds();
}

bool HttpSceneController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/scenes/library",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->listScenes(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/scenes/library/item",
            GetWithParams{
                [this](HttpRequestContext& context, RouteParameters&&) -> lumalink::http::handlers::HandlerResult
                { return this->getScene(queryValue(context, "sceneId")); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/scenes/lookups",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->listBuiltInLookups(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/scenes/apply",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->applyScene(std::move(body)); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/scenes/library/item",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->upsertScene(std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/scenes/library/item",
            GetWithParams{
                [this](HttpRequestContext& context, RouteParameters&&) -> lumalink::http::handlers::HandlerResult
                { return this->removeScene(queryValue(context, "sceneId")); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/scenes/curation/homepage",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->getHomepageSceneIds(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/scenes/curation/homepage",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->setHomepageSceneIds(std::move(body)); }})
        .allowMethods("PUT");

    return true;
}

bool HttpSceneController::registerOpenApi(http::openapi::ModuleOpenApiBuilder* accessor) const
{
    (void)accessor;
    return true;
}

} // namespace lumalink