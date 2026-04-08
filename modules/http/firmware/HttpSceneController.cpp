#include "modules/http/firmware/HttpSceneController.h"

#include "modules/http/firmware/HttpCommonSerialization.h"
#include "modules/http/firmware/HttpOpenApiSupport.h"
#include "modules/http/firmware/HttpSceneJsonSpecs.h"

namespace lumalink
{

namespace
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using RouteParameters = lumalink::http::handlers::RouteParameters;
using GetWithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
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

constexpr const char* SceneSchemasJson = R"json({
    "SceneLookupChoiceValue": {"oneOf": [{"type": "string"}, {"type": "integer"}, {"type": "number"}]},
    "SceneLookupChoice": {"type": "object", "required": ["displayName", "value"], "properties": {"displayName": {"type": "string"}, "value": {"$ref": "#/components/schemas/SceneLookupChoiceValue"}}},
    "SceneBuiltInLookupDefinition": {"type": "object", "required": ["builtInType", "choices"], "properties": {"builtInType": {"type": "string"}, "choices": {"type": "array", "items": {"$ref": "#/components/schemas/SceneLookupChoice"}}}},
    "SceneAbstractParameterDescriptor": {"type": "object", "required": ["id", "displayName", "type"], "properties": {"id": {"type": "string"}, "displayName": {"type": "string"}, "type": {"type": "string", "enum": ["Slider", "Toggle", "Select", "Lookup"]}, "minValue": {"type": "integer"}, "maxValue": {"type": "integer"}, "defaultValue": {"type": "integer"}, "choices": {"type": "array", "items": {"$ref": "#/components/schemas/SceneLookupChoice"}}, "defaultChoice": {"type": "integer", "minimum": 0}, "builtInType": {"type": "string"}, "unit": {"type": "string"}, "icon": {"type": "string"}}},
    "SceneExpressionValue": {"type": "object", "required": ["expr"], "properties": {"expr": {"type": "string"}}},
    "SceneReferenceValue": {"type": "object", "required": ["ref"], "properties": {"ref": {"type": "string"}}},
    "SceneStageParameterValue": {"oneOf": [{"$ref": "#/components/schemas/ScalarValue"}, {"$ref": "#/components/schemas/SceneExpressionValue"}, {"$ref": "#/components/schemas/SceneReferenceValue"}]},
    "SceneStageParameters": {"type": "object", "additionalProperties": {"$ref": "#/components/schemas/SceneStageParameterValue"}},
    "SceneStageRecord": {"type": "object", "required": ["stageIndex", "effectId", "parameters"], "properties": {"stageIndex": {"type": "integer", "minimum": 0}, "effectId": {"type": "string"}, "parameters": {"$ref": "#/components/schemas/SceneStageParameters"}}},
    "SceneDefinitionRecord": {"type": "object", "required": ["schemaVersion", "kind", "id", "displayName", "description", "tags", "version", "abstractParameters", "stages"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "kind": {"type": "string", "const": "scene-definition"}, "id": {"type": "string"}, "displayName": {"type": "string"}, "description": {"type": "string"}, "tags": {"type": "array", "items": {"type": "string"}}, "version": {"type": "integer", "minimum": 1}, "abstractParameters": {"type": "array", "items": {"$ref": "#/components/schemas/SceneAbstractParameterDescriptor"}}, "stages": {"type": "array", "items": {"$ref": "#/components/schemas/SceneStageRecord"}}}},
    "SceneLibraryListResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "scenes"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "scenes": {"type": "array", "items": {"$ref": "#/components/schemas/SceneDefinitionRecord"}}}},
    "SceneLibraryItemResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "scene"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "scene": {"$ref": "#/components/schemas/SceneDefinitionRecord"}}},
    "SceneMutationResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "sceneId"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "sceneId": {"type": "string"}}},
    "SceneApplyRequest": {"type": "object", "required": ["sceneId", "segmentKeys"], "properties": {"sceneId": {"type": "string"}, "segmentKeys": {"type": "array", "minItems": 1, "items": {"type": "string"}}, "abstractParameters": {"type": "array", "items": {"$ref": "#/components/schemas/NamedValue"}}}},
    "SceneBuiltInLookupListResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "builtInLookups"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "builtInLookups": {"type": "array", "items": {"$ref": "#/components/schemas/SceneBuiltInLookupDefinition"}}}},
    "HomepageSceneCurationRequest": {"type": "object", "required": ["sceneIds"], "properties": {"sceneIds": {"type": "array", "items": {"type": "string"}}}},
    "HomepageSceneCurationResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "sceneIds"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "sceneIds": {"type": "array", "items": {"type": "string"}}}}
})json";

[[nodiscard]] bool registerSceneOpenApiSchemas(IHttpOpenApiAccessor& accessor)
{
    return http_openapi_support::registerCommonSchemas(accessor) &&
           http_openapi_support::registerSchemaComponents(accessor, SceneSchemasJson);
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
            return mutationResponse("applied", result.stateVersion, result.previousStateVersion);
        case SceneApplyMutationOutcome::NoChange:
            return mutationResponse("noChange", result.stateVersion, result.previousStateVersion);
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

[[nodiscard]] bool parseSceneApplyRequestBody(JsonDocument& body, SceneApplyRequest& request, std::string& error)
{
    const auto decoded =
        deserializeBody<SceneApplyRequest, http_scene_json::SceneApplyRequestSpec>(body.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        error = "Request body must be a valid SceneApplyRequest payload";
        return false;
    }

    request = std::move(*decoded);
    return validateSceneApplyRequest(request, error);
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
    http_scene_json::SceneLibraryListResponse responseView;
    responseView.schemaVersion = HttpApiSchemaVersion;
    responseView.stateVersion = sceneManager_.libraryVersion();
    responseView.scenes = sceneManager_.scenes();

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_scene_json::SceneLibraryListResponseSpec>(responseView, response);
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

    const http_scene_json::SceneLibraryItemResponse responseView{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = sceneManager_.libraryVersion(),
        .scene = *record,
    };

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_scene_json::SceneLibraryItemResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene definition response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSceneController::listBuiltInLookups() const
{
    http_scene_json::SceneBuiltInLookupListResponse responseView;
    responseView.schemaVersion = HttpApiSchemaVersion;
    responseView.stateVersion = static_cast<uint32_t>(sceneManager_.libraryVersion());

    const std::span<const SceneBuiltInLookupDefinition> builtInLookups = SceneManager::builtInLookups();
    responseView.builtInLookups.assign(builtInLookups.begin(), builtInLookups.end());

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_scene_json::SceneBuiltInLookupListResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene lookup response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSceneController::applyScene(JsonDocument&& body) const
{
    SceneApplyRequest request;
    std::string error;
    if (!parseSceneApplyRequestBody(body, request, error))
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

    const http_scene_json::SceneMutationResponse responseView{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = static_cast<uint32_t>(sceneManager_.libraryVersion()),
        .sceneId = std::string(body["id"] | ""),
    };

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_scene_json::SceneMutationResponseSpec>(responseView, response);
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

    const http_scene_json::SceneMutationResponse responseView{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = static_cast<uint32_t>(sceneManager_.libraryVersion()),
        .sceneId = std::string(sceneId),
    };

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_scene_json::SceneMutationResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene removal response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSceneController::getHomepageSceneIds() const
{
    http_scene_json::HomepageSceneCurationResponse responseView;
    responseView.schemaVersion = HttpApiSchemaVersion;
    responseView.stateVersion = static_cast<uint32_t>(sceneManager_.libraryVersion());

    const std::span<const std::string> sceneIds = sceneManager_.homepageSceneIds();
    responseView.sceneIds.assign(sceneIds.begin(), sceneIds.end());

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_scene_json::HomepageSceneCurationResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Homepage scene curation response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSceneController::setHomepageSceneIds(JsonDocument&& body) const
{
    const auto decoded =
        deserializeBody<http_scene_json::HomepageSceneCurationRequest,
                        http_scene_json::HomepageSceneCurationRequestSpec>(body.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Request body must be a valid HomepageSceneCurationRequest payload");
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

bool HttpSceneController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    const bool schemasOk = registerSceneOpenApiSchemas(*accessor);

    JsonDocument sceneLibraryDoc;
    JsonObject sceneLibraryRoot = sceneLibraryDoc.to<JsonObject>();
    JsonObject sceneLibraryGet = sceneLibraryRoot["get"].to<JsonObject>();
    sceneLibraryGet["operationId"] = "listScenes";
    sceneLibraryGet["summary"] = "List persisted scene definitions.";
    http_openapi_support::addJsonResponse(sceneLibraryGet, "200", "Scene library response.",
                                          "SceneLibraryListResponse");

    JsonDocument sceneItemDoc;
    JsonObject sceneItemRoot = sceneItemDoc.to<JsonObject>();
    JsonObject sceneItemGet = sceneItemRoot["get"].to<JsonObject>();
    sceneItemGet["operationId"] = "getSceneDefinition";
    sceneItemGet["summary"] = "Get a scene definition by id.";
    JsonArray sceneItemGetParameters = sceneItemGet["parameters"].to<JsonArray>();
    JsonObject sceneIdParam = sceneItemGetParameters.add<JsonObject>();
    sceneIdParam["name"] = "sceneId";
    sceneIdParam["in"] = "query";
    sceneIdParam["required"] = true;
    sceneIdParam["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(sceneItemGet, "200", "Scene definition response.",
                                          "SceneLibraryItemResponse");
    http_openapi_support::addProblemResponse(sceneItemGet, "400", "Invalid scene lookup request.");
    http_openapi_support::addProblemResponse(sceneItemGet, "404", "Scene definition not found.");

    JsonObject sceneItemPut = sceneItemRoot["put"].to<JsonObject>();
    sceneItemPut["operationId"] = "upsertSceneDefinition";
    sceneItemPut["summary"] = "Create or update a scene definition.";
    http_openapi_support::addJsonRequestBody(sceneItemPut, "SceneDefinitionRecord");
    http_openapi_support::addJsonResponse(sceneItemPut, "200", "Scene mutation response.", "SceneMutationResponse");
    http_openapi_support::addProblemResponse(sceneItemPut, "400", "Invalid scene mutation request.");
    http_openapi_support::addProblemResponse(sceneItemPut, "409", "Scene mutation conflict.");

    JsonObject sceneItemDelete = sceneItemRoot["delete"].to<JsonObject>();
    sceneItemDelete["operationId"] = "removeSceneDefinition";
    sceneItemDelete["summary"] = "Remove a scene definition.";
    JsonArray sceneItemDeleteParameters = sceneItemDelete["parameters"].to<JsonArray>();
    JsonObject deleteSceneIdParam = sceneItemDeleteParameters.add<JsonObject>();
    deleteSceneIdParam["name"] = "sceneId";
    deleteSceneIdParam["in"] = "query";
    deleteSceneIdParam["required"] = true;
    deleteSceneIdParam["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(sceneItemDelete, "200", "Scene removal response.", "SceneMutationResponse");
    http_openapi_support::addProblemResponse(sceneItemDelete, "400", "Invalid scene removal request.");
    http_openapi_support::addProblemResponse(sceneItemDelete, "404", "Scene definition not found.");
    http_openapi_support::addProblemResponse(sceneItemDelete, "409", "Scene removal conflict.");

    JsonDocument sceneLookupDoc;
    JsonObject sceneLookupRoot = sceneLookupDoc.to<JsonObject>();
    JsonObject sceneLookupGet = sceneLookupRoot["get"].to<JsonObject>();
    sceneLookupGet["operationId"] = "listSceneBuiltInLookups";
    sceneLookupGet["summary"] = "List built-in Scene lookup definitions and choices.";
    http_openapi_support::addJsonResponse(sceneLookupGet, "200", "Built-in Scene lookup response.",
                                          "SceneBuiltInLookupListResponse");

    JsonDocument sceneApplyDoc;
    JsonObject sceneApplyRoot = sceneApplyDoc.to<JsonObject>();
    JsonObject sceneApplyPost = sceneApplyRoot["post"].to<JsonObject>();
    sceneApplyPost["operationId"] = "applySceneDefinition";
    sceneApplyPost["summary"] = "Apply a Scene definition to one or more render segments.";
    http_openapi_support::addJsonRequestBody(sceneApplyPost, "SceneApplyRequest");
    http_openapi_support::addJsonResponse(sceneApplyPost, "200", "Scene apply mutation response.", "MutationEnvelope");
    http_openapi_support::addProblemResponse(sceneApplyPost, "400", "Invalid scene apply request.");
    http_openapi_support::addProblemResponse(sceneApplyPost, "404", "Scene definition or target segment not found.");
    http_openapi_support::addProblemResponse(sceneApplyPost, "409", "Scene apply conflict.");

    JsonDocument homepageDoc;
    JsonObject homepageRoot = homepageDoc.to<JsonObject>();
    JsonObject homepageGet = homepageRoot["get"].to<JsonObject>();
    homepageGet["operationId"] = "getHomepageSceneIds";
    homepageGet["summary"] = "Get homepage scene curation ids.";
    http_openapi_support::addJsonResponse(homepageGet, "200", "Homepage scene curation response.",
                                          "HomepageSceneCurationResponse");

    JsonObject homepagePut = homepageRoot["put"].to<JsonObject>();
    homepagePut["operationId"] = "setHomepageSceneIds";
    homepagePut["summary"] = "Replace homepage scene curation ids.";
    http_openapi_support::addJsonRequestBody(homepagePut, "HomepageSceneCurationRequest");
    http_openapi_support::addJsonResponse(homepagePut, "200", "Homepage scene curation response.",
                                          "HomepageSceneCurationResponse");
    http_openapi_support::addProblemResponse(homepagePut, "400", "Invalid homepage scene curation request.");
    http_openapi_support::addProblemResponse(homepagePut, "409", "Homepage scene curation conflict.");

    const bool libraryOk = accessor->registerRoute("/api/scenes/library", sceneLibraryDoc);
    const bool itemOk = accessor->registerRoute("/api/scenes/library/item", sceneItemDoc);
    const bool lookupsOk = accessor->registerRoute("/api/scenes/lookups", sceneLookupDoc);
    const bool applyOk = accessor->registerRoute("/api/scenes/apply", sceneApplyDoc);
    const bool homepageOk = accessor->registerRoute("/api/scenes/curation/homepage", homepageDoc);
    return schemasOk && libraryOk && itemOk && lookupsOk && applyOk && homepageOk;
}

} // namespace lumalink