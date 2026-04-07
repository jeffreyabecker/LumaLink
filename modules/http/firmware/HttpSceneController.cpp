#include "modules/http/firmware/HttpSceneController.h"

#include "modules/http/firmware/HttpCommonSerialization.h"
#include "modules/http/firmware/HttpOpenApiSupport.h"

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

[[nodiscard]] bool writeSceneDocument(JsonVariant target, const SceneDefinitionRecord& record)
{
    JsonDocument sceneDocument;
    if (!SceneManager::serializeSceneDocument(record, sceneDocument))
    {
        return false;
    }

    return target.set(sceneDocument.as<JsonObjectConst>());
}

void writeBuiltInLookupDefinition(JsonObject target, const SceneBuiltInLookupDefinition& definition)
{
    target["builtInType"] = std::string(definition.builtInType);
    JsonArray choices = target["choices"].to<JsonArray>();
    for (const SceneLookupChoice& choice : definition.choices)
    {
        JsonObject choiceJson = choices.add<JsonObject>();
        choiceJson["displayName"] = choice.displayName;

        if (std::holds_alternative<int32_t>(choice.value))
        {
            choiceJson["value"] = std::get<int32_t>(choice.value);
            continue;
        }

        if (std::holds_alternative<double>(choice.value))
        {
            choiceJson["value"] = std::get<double>(choice.value);
            continue;
        }

        choiceJson["value"] = std::get<std::string>(choice.value);
    }
}

[[nodiscard]] lumalink::http::handlers::HandlerResult
mutationEnvelopeResponse(const std::string_view outcome, const uint32_t stateVersion,
                         const std::optional<uint32_t> previousStateVersion = std::nullopt)
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["outcome"] = std::string(outcome);
    root["stateVersion"] = stateVersion;
    if (previousStateVersion.has_value())
    {
        root["previousStateVersion"] = *previousStateVersion;
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

[[nodiscard]] lumalink::http::handlers::HandlerResult sceneApplyMutationResponse(const SceneApplyMutationResult& result)
{
    switch (result.outcome)
    {
        case SceneApplyMutationOutcome::Applied:
            return mutationEnvelopeResponse("applied", result.stateVersion, result.previousStateVersion);
        case SceneApplyMutationOutcome::NoChange:
            return mutationEnvelopeResponse("noChange", result.stateVersion, result.previousStateVersion);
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

[[nodiscard]] bool parseSceneApplyRequestBody(JsonDocument& body, SceneApplyRequest& request, std::string& error)
{
    const std::string sceneId = body["sceneId"] | "";
    if (sceneId.empty())
    {
        error = "Field 'sceneId' is required";
        return false;
    }

    JsonArrayConst segmentKeysJson = body["segmentKeys"].as<JsonArrayConst>();
    if (segmentKeysJson.isNull() || segmentKeysJson.size() == 0)
    {
        error = "Field 'segmentKeys' must be a non-empty array";
        return false;
    }

    request = SceneApplyRequest{};
    request.sceneId = sceneId;
    request.segmentKeys.reserve(segmentKeysJson.size());
    for (JsonVariantConst value : segmentKeysJson)
    {
        if (!value.is<const char*>())
        {
            error = "Field 'segmentKeys' must contain only strings";
            return false;
        }

        const std::string segmentKey = value | "";
        if (segmentKey.empty())
        {
            error = "Field 'segmentKeys' must not contain empty keys";
            return false;
        }

        request.segmentKeys.push_back(segmentKey);
    }

    JsonArrayConst parametersJson = body["abstractParameters"].as<JsonArrayConst>();
    request.abstractParameters.reserve(parametersJson.size());
    for (JsonVariantConst parameterValue : parametersJson)
    {
        JsonObjectConst parameterObject = parameterValue.as<JsonObjectConst>();
        if (parameterObject.isNull())
        {
            error = "Field 'abstractParameters' must contain objects with 'id' and 'value'";
            return false;
        }

        const std::string parameterId = parameterObject["id"] | "";
        if (parameterId.empty() || parameterObject["value"].isNull())
        {
            error = "Each abstract parameter must contain 'id' and 'value'";
            return false;
        }

        SceneAbstractParameterInput input;
        input.id = parameterId;

        const JsonVariantConst inputValue = parameterObject["value"];
        if (inputValue.is<bool>())
        {
            input.value = inputValue | false;
        }
        else if (inputValue.is<int>() || inputValue.is<long>() || inputValue.is<int32_t>())
        {
            input.value = static_cast<int32_t>(inputValue | 0);
        }
        else if (inputValue.is<const char*>())
        {
            input.value = std::string(inputValue | "");
        }
        else
        {
            error = "Abstract parameter values must be integer, boolean, or string";
            return false;
        }

        request.abstractParameters.push_back(std::move(input));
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
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = sceneManager_.libraryVersion();

    JsonArray scenes = root["scenes"].to<JsonArray>();
    for (const SceneDefinitionRecord& record : sceneManager_.scenes())
    {
        JsonObject scene = scenes.add<JsonObject>();
        if (!writeSceneDocument(scene, record))
        {
            return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                                   "Scene library response could not be serialized");
        }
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
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = sceneManager_.libraryVersion();
    JsonObject scene = root["scene"].to<JsonObject>();
    if (!writeSceneDocument(scene, *record))
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Scene definition response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSceneController::listBuiltInLookups() const
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = sceneManager_.libraryVersion();

    JsonArray builtInLookups = root["builtInLookups"].to<JsonArray>();
    for (const SceneBuiltInLookupDefinition& definition : SceneManager::builtInLookups())
    {
        JsonObject lookupJson = builtInLookups.add<JsonObject>();
        writeBuiltInLookupDefinition(lookupJson, definition);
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

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = sceneManager_.libraryVersion();
    root["sceneId"] = std::string(body["id"] | "");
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
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = sceneManager_.libraryVersion();
    root["sceneId"] = std::string(sceneId);
    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSceneController::getHomepageSceneIds() const
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = sceneManager_.libraryVersion();
    JsonArray sceneIds = root["sceneIds"].to<JsonArray>();
    for (const std::string& sceneId : sceneManager_.homepageSceneIds())
    {
        sceneIds.add(sceneId);
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSceneController::setHomepageSceneIds(JsonDocument&& body) const
{
    if (!body["sceneIds"].is<JsonArrayConst>())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'sceneIds' must be an array");
    }

    std::vector<std::string> sceneIds;
    JsonArrayConst inputIds = body["sceneIds"].as<JsonArrayConst>();
    sceneIds.reserve(inputIds.size());
    for (JsonVariantConst value : inputIds)
    {
        if (!value.is<const char*>())
        {
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                                   "Field 'sceneIds' must contain only strings");
        }

        const char* sceneId = value | "";
        if (sceneId[0] == '\0')
        {
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                                   "Field 'sceneIds' must not contain empty ids");
        }

        sceneIds.push_back(std::string(sceneId));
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