#include "modules/effects_core/firmware/api/SceneController.h"

#include "modules/http/firmware/HttpBuild.h"
#include "modules/http/firmware/Common.h"

namespace lumalink::module::http
{

namespace
{

constexpr const char* SceneLibraryComponentName = "SceneLibrary";
constexpr const char* SceneDefinitionDocumentComponentName = "SceneDefinitionDocument";
constexpr const char* SceneIdComponentName = "SceneId";
constexpr const char* HomepageSceneCurationComponentName = "HomepageSceneCuration";
constexpr const char* HomepageSceneCurationRequestComponentName = "HomepageSceneCurationRequest";

HandlerResult sceneApplyMutationResponse(const SceneApplyMutationResult& result)
{
    switch (result.outcome)
    {
        case SceneApplyMutationOutcome::Applied:
            return mutationResponse("applied");
        case SceneApplyMutationOutcome::NoChange:
            return mutationResponse("noChange");
        case SceneApplyMutationOutcome::InvalidRequest:
            return problemResponse(HttpStatus::BadRequest(), "invalid_request", "Scene apply request was invalid");
        case SceneApplyMutationOutcome::NotFound:
            return problemResponse(HttpStatus::NotFound(), "not_found",
                                   "Scene definition or target segment was not found");
        case SceneApplyMutationOutcome::Conflict:
            return problemResponse(HttpStatus::Conflict(), "conflict", "Scene apply request could not be applied");
    }

    return problemResponse(HttpStatus::Conflict(), "conflict", "Scene apply request could not be applied");
}

bool validateSceneApplyRequest(const SceneApplyRequest& request, std::string& error)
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

bool validateHomepageSceneIds(const std::vector<std::string>& sceneIds, std::string& error)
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
        return problemResponse(HttpStatus::Conflict(), "conflict", "Scene library response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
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
        return problemResponse(HttpStatus::NotFound(), "not_found", "Scene definition was not found");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneDefinitionDocumentSpec>(*record, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Scene definition response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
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
        return problemResponse(HttpStatus::Conflict(), "conflict", "Scene lookup response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::applyScene(HttpRequestContext& context, JsonDocument&& body) const
{
    (void)context;
    const auto decoded =
        lumalink::json::deserialize<SceneApplyRequest, SceneApplyRequestSpec>(body.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        return parserErrorResponse(decoded.error(), "Failed to parse scene apply request");
    }

    SceneApplyRequest request = *decoded;
    std::string error;
    if (!validateSceneApplyRequest(request, error))
    {
        return problemResponse(HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    return sceneApplyMutationResponse(sceneApplicationService_.applyScene(request));
}

HandlerResult SceneController::upsertScene(HttpRequestContext& context, RouteParameters&& params,
                                           JsonDocument&& body) const
{
    (void)context;
    const auto sceneId = routeParam(params, "sceneId");
    if (!sceneId.has_value())
    {
        return problemResponse(sceneId.error().first, sceneId.error().second);
    }

    SceneDefinitionRecord record;
    auto decoded = lumalink::json::deserialize<SceneDefinitionRecord, SceneDefinitionDocumentSpec>(body.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        return parserErrorResponse(decoded.error(), "Failed to parse scene definition document");
    }

    record = *decoded;

    if (record.id.empty())
    {
        record.id = *sceneId;
    }
    else if (record.id != *sceneId)
    {
        return problemResponse(HttpStatus::BadRequest(), "invalid_request",
                               "Body field 'id' must match route parameter 'sceneId'");
    }

    const std::string persistedSceneId = record.id;

    if (!sceneManager_.upsertScene(std::move(record)))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Scene definition could not be persisted");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneIdSpec>(persistedSceneId, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Scene mutation response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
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
        return problemResponse(HttpStatus::NotFound(), "not_found", "Scene definition was not found");
    }

    if (!sceneManager_.removeScene(*sceneId))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Scene definition could not be removed");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SceneIdSpec>(*sceneId, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Scene removal response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::getHomepageSceneIds(HttpRequestContext& context) const
{
    (void)context;
    const std::vector<std::string> responseView = sceneManager_.homepageSceneIds();

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<HomepageSceneCurationSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict",
                               "Homepage scene curation response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult SceneController::setHomepageSceneIds(HttpRequestContext& context, JsonDocument&& body) const
{
    const auto decoded = lumalink::json::deserialize<HomepageSceneCurationRequest, HomepageSceneCurationRequestSpec>(
        body.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        return parserErrorResponse(decoded.error(), "Failed to parse homepage scene curation request");
    }

    std::vector<std::string> sceneIds = decoded->sceneIds;
    std::string error;
    if (!validateHomepageSceneIds(sceneIds, error))
    {
        return problemResponse(HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    if (!sceneManager_.setHomepageSceneIds(std::move(sceneIds)))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Homepage scene curation could not be persisted");
    }

    return getHomepageSceneIds(context);
}

bool SceneController::setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* accessor)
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
            BodyWithParams{
                [this](HttpRequestContext& context, RouteParameters&& params, JsonDocument&& body) -> HandlerResult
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

    if constexpr (!HttpOpenApiEnabled)
    {
        return true;
    }

    if (accessor == nullptr)
    {
        return true;
    }

    if (!accessor->registerSchemaComponent<SceneLibrarySpec>(SceneLibraryComponentName) ||
        !accessor->registerSchemaComponent<SceneDefinitionDocumentSpec>(SceneDefinitionDocumentComponentName) ||
        !accessor->registerSchemaComponent<SceneIdSpec>(SceneIdComponentName) ||
        !accessor->registerSchemaComponent<HomepageSceneCurationSpec>(HomepageSceneCurationComponentName) ||
        !accessor->registerSchemaComponent<HomepageSceneCurationRequestSpec>(HomepageSceneCurationRequestComponentName))
    {
        return false;
    }

    accessor->addRoute("/api/scenes/saved",
                       [](openapi::RouteBuilder& builder)
                       {
                           builder.get()
                               .operationId("listScenes")
                               .summary("List saved scenes")
                               .description("Lists persisted scene-definition records.")
                               .jsonComponentResponse(HttpStatus::Ok(), SceneLibraryComponentName, "Saved scenes.");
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
                .jsonComponentResponse(HttpStatus::Ok(), SceneDefinitionDocumentComponentName, "Saved scene.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::NotFound(), "Saved scene was not found.");

            builder.put()
                .operationId("upsertSceneDefinition")
                .summary("Store a saved scene")
                .description("Creates or updates a persisted scene definition at the provided id.")
                .parameter("sceneId", "path", "string", true, "Saved scene id.")
                .jsonComponentRequestBody(SceneDefinitionDocumentComponentName)
                .jsonComponentResponse(HttpStatus::Ok(), SceneIdComponentName, "Stored scene id.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::BadRequest(), "Saved scene request was invalid.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::Conflict(), "Saved scene could not be persisted.");

            builder.del()
                .operationId("removeSceneDefinition")
                .summary("Remove a saved scene")
                .description("Removes a persisted scene definition by id.")
                .parameter("sceneId", "path", "string", true, "Saved scene id.")
                .jsonComponentResponse(HttpStatus::Ok(), SceneIdComponentName, "Removed scene id.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::NotFound(), "Saved scene was not found.");
        });

    accessor->addRoute(
        "/api/scenes/homepage",
        [](openapi::RouteBuilder& builder)
        {
            builder.get()
                .operationId("getHomepageSceneIds")
                .summary("Get homepage scene curation")
                .description("Returns the ordered scene ids curated for homepage display.")
                .jsonComponentResponse(HttpStatus::Ok(), HomepageSceneCurationComponentName, "Homepage scene ids.");

            builder.put()
                .operationId("setHomepageSceneIds")
                .summary("Set homepage scene curation")
                .description("Replaces the ordered homepage scene ids.")
                .jsonComponentRequestBody(HomepageSceneCurationRequestComponentName)
                .jsonComponentResponse(HttpStatus::Ok(), HomepageSceneCurationComponentName,
                                       "Updated homepage scene ids.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::BadRequest(), "Homepage scene ids were invalid.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::Conflict(),
                                                   "Homepage scene curation could not be persisted.");
        });

    return true;
}

} // namespace lumalink::module::http