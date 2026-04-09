#include "modules/http/firmware/SceneController.h"

#include "modules/http/firmware/Common.h"

namespace lumalink::module::http
{

namespace
{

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
    (void)context;
    const auto sceneId = routeParam(params, "sceneId");
    if (!sceneId.has_value())
    {
        return problemResponse(sceneId.error().first, sceneId.error().second);
    }

    const std::optional<SceneDefinitionRecord> record = sceneManager_.findScene(*sceneId);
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

HandlerResult SceneController::upsertScene(HttpRequestContext& context, RouteParameters&& params, JsonDocument&& body) const
{
    (void)context;
    const auto sceneId = routeParam(params, "sceneId");
    if (!sceneId.has_value())
    {
        return problemResponse(sceneId.error().first, sceneId.error().second);
    }

    SceneDefinitionRecord record;
    if (!SceneManager::parseSceneDocument(body, record))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Request body must be a valid scene-definition document");
    }

    if (record.id.empty())
    {
        record.id = *sceneId;
    }
    else if (record.id != *sceneId)
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Body field 'id' must match route parameter 'sceneId'");
    }

    const std::string persistedSceneId = record.id;

    if (!sceneManager_.upsertScene(std::move(record)))
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene definition could not be persisted");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneIdSpec>(persistedSceneId, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene mutation response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::removeScene(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const auto sceneId = routeParam(params, "sceneId");
    if (!sceneId.has_value())
    {
        return problemResponse(sceneId.error().first, sceneId.error().second);
    }

    if (!sceneManager_.findScene(*sceneId).has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Scene definition was not found");
    }

    if (!sceneManager_.removeScene(*sceneId))
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene definition could not be removed");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneIdSpec>(*sceneId, response);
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
            "/api/scenes/saved",
            WithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return listScenes(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/scenes/saved/:sceneId"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return getScene(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/scenes/lookups",
            WithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return listBuiltInLookups(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/scenes/apply",
            BodyWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return applyScene(context, std::move(body)); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/scenes/saved/:sceneId"),
            BodyWithParams{[this](HttpRequestContext& context, RouteParameters&& params, JsonDocument&& body) -> HandlerResult
                           { return upsertScene(context, std::move(params), std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/scenes/saved/:sceneId"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return removeScene(context, std::move(params)); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>("/api/scenes/homepage",
                                                  WithoutParams{[this](HttpRequestContext& context) -> HandlerResult
                                                                { return getHomepageSceneIds(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/scenes/homepage",
            BodyWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return setHomepageSceneIds(context, std::move(body)); }})
        .allowMethods("PUT");

    return true;
}

bool SceneController::registerOpenApi(openapi::OpenApiBuilder* accessor) const
{
    if (accessor == nullptr)
    {
        return true;
    }

    accessor->addRoute(
        "/api/scenes/saved",
        [](openapi::RouteBuilder& builder)
        {
            builder.get()
                .operationId("listScenes")
                .summary("List saved scenes")
                .description("Lists persisted scene-definition records.")
                .jsonResponse<SceneLibrarySpec>(lumalink::http::core::HttpStatus::Ok(), "Saved scenes.");
        });

    accessor->addRoute(
        "/api/scenes/saved/{sceneId}",
        [](openapi::RouteBuilder& builder)
        {
            builder.get()
                .operationId("getSceneDefinition")
                .summary("Get a saved scene")
                .description("Returns a persisted scene definition by id.")
                .parameter("sceneId", "path", "string", true, "Saved scene id.")
                .jsonResponse<SceneDefinitionDocumentSpec>(lumalink::http::core::HttpStatus::Ok(), "Saved scene.")
                .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                   "Saved scene was not found.");

            builder.put()
                .operationId("upsertSceneDefinition")
                .summary("Store a saved scene")
                .description("Creates or updates a persisted scene definition at the provided id.")
                .parameter("sceneId", "path", "string", true, "Saved scene id.")
                .jsonRequestBody<SceneDefinitionDocumentSpec>()
                .jsonResponse<SceneIdSpec>(lumalink::http::core::HttpStatus::Ok(), "Stored scene id.")
                .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::BadRequest(),
                                                   "Saved scene request was invalid.")
                .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::Conflict(),
                                                   "Saved scene could not be persisted.");

            builder.del()
                .operationId("removeSceneDefinition")
                .summary("Remove a saved scene")
                .description("Removes a persisted scene definition by id.")
                .parameter("sceneId", "path", "string", true, "Saved scene id.")
                .jsonResponse<SceneIdSpec>(lumalink::http::core::HttpStatus::Ok(), "Removed scene id.")
                .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                   "Saved scene was not found.");
        });

    accessor->addRoute(
        "/api/scenes/homepage",
        [](openapi::RouteBuilder& builder)
        {
            builder.get()
                .operationId("getHomepageSceneIds")
                .summary("Get homepage scene curation")
                .description("Returns the ordered scene ids curated for homepage display.")
                .jsonResponse<HomepageSceneCurationSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                         "Homepage scene ids.");

            builder.put()
                .operationId("setHomepageSceneIds")
                .summary("Set homepage scene curation")
                .description("Replaces the ordered homepage scene ids.")
                .jsonRequestBody<HomepageSceneCurationRequestSpec>()
                .jsonResponse<HomepageSceneCurationSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                         "Updated homepage scene ids.")
                .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::BadRequest(),
                                                   "Homepage scene ids were invalid.")
                .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::Conflict(),
                                                   "Homepage scene curation could not be persisted.");
        });

    return true;
}

} // namespace lumalink::module::http