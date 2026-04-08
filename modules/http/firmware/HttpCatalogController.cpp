#include "modules/http/firmware/HttpCatalogController.h"

#include "modules/http/firmware/HttpCommonSerialization.h"
#include "modules/http/firmware/HttpCatalogJsonSpecs.h"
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

constexpr const char* CatalogSchemasJson = R"json({
    "EffectParameterOption": {"type": "object", "required": ["id", "displayName"], "properties": {"id": {"type": "string"}, "displayName": {"type": "string"}}},
    "EffectParameterDescriptor": {"type": "object", "required": ["id", "displayName", "icon", "valueType", "controlType", "initialValue", "minValue", "maxValue", "options"], "properties": {"id": {"type": "string"}, "displayName": {"type": "string"}, "icon": {"type": "string"}, "valueType": {"type": "string"}, "controlType": {"type": "string"}, "initialValue": {"$ref": "#/components/schemas/ScalarValue"}, "minValue": {"$ref": "#/components/schemas/ScalarValue"}, "maxValue": {"$ref": "#/components/schemas/ScalarValue"}, "options": {"type": "array", "items": {"$ref": "#/components/schemas/EffectParameterOption"}}, "unit": {"type": "string"}}},
    "EffectCatalogEntry": {"type": "object", "required": ["id", "displayName", "sourceModule", "description", "tags", "parameters"], "properties": {"id": {"type": "string"}, "displayName": {"type": "string"}, "sourceModule": {"type": "string"}, "description": {"type": "string"}, "tags": {"type": "array", "items": {"type": "string"}}, "parameters": {"type": "array", "items": {"$ref": "#/components/schemas/EffectParameterDescriptor"}}}},
    "EffectCatalog": {"type": "array", "items": {"$ref": "#/components/schemas/EffectCatalogEntry"}},
    "PaletteCatalogEntry": {"type": "object", "required": ["id", "displayName", "parameters"], "properties": {"id": {"type": "string"}, "displayName": {"type": "string"}, "parameters": {"type": "array", "items": {"$ref": "#/components/schemas/EffectParameterDescriptor"}}}},
    "PaletteCatalog": {"type": "array", "items": {"$ref": "#/components/schemas/PaletteCatalogEntry"}},
    "StoppedPaletteRecord": {"type": "object", "required": ["id", "displayName", "stops"], "properties": {"id": {"type": "string"}, "displayName": {"type": "string"}, "stops": {"type": "string"}}},
    "StoppedPaletteList": {"type": "array", "items": {"$ref": "#/components/schemas/StoppedPaletteRecord"}},
    "StoppedPaletteMutationRequest": {"type": "object", "required": ["id", "displayName", "stops"], "properties": {"id": {"type": "string"}, "displayName": {"type": "string"}, "stops": {"type": "string"}}},
    "StoppedPaletteId": {"type": "string"},
    "HomepagePaletteCurationRequest": {"type": "object", "required": ["paletteIds"], "properties": {"paletteIds": {"type": "array", "items": {"type": "string"}}}},
    "HomepagePaletteCuration": {"type": "array", "items": {"type": "string"}}
})json";

[[nodiscard]] bool registerCatalogOpenApiSchemas(http::openapi::OpenApiBuilder& accessor)
{
    return http_openapi_support::registerCommonSchemas(accessor) &&
           http_openapi_support::registerSchemaComponents(accessor, CatalogSchemasJson);
}

[[nodiscard]] std::string queryValue(const HttpRequestContext& context, const std::string_view key)
{
    const std::optional<std::string> value = context.uriView().queryView().get(std::string(key));
    return value.value_or(std::string{});
}

} // namespace

HttpCatalogController::HttpCatalogController(const EffectManager& effectManager,
                                             PaletteCatalogStore& paletteCatalogStore)
    : effectManager_(effectManager), paletteCatalogStore_(paletteCatalogStore)
{
}

lumalink::http::handlers::HandlerResult HttpCatalogController::getEffects() const
{
    const std::span<const render::EffectRegistration> effects = effectManager_.registrations();
    JsonDocument response;
    JsonArray responseView = response.to<JsonArray>();

    for (const render::EffectRegistration& registration : effects)
    {
        JsonObject entry = responseView.add<JsonObject>();
        entry["id"] = registration.id;
        entry["displayName"] = registration.displayName;
        entry["sourceModule"] = registration.sourceModule;
        entry["description"] = registration.description;
        entry["tags"] = registration.tags;

        const auto encodedParameters = lumalink::json::serialize<
            lumalink::json::spec::array_of<render::EffectParameterDescriptorSpec>>(registration.parameters,
                                                                                    entry["parameters"]);
        if (!encodedParameters.has_value())
        {
            return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                                   "Effect catalog response could not be serialized");
        }
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpCatalogController::getPalettes() const
{
    std::vector<PaletteCatalogEntry> responseView;
    responseView.reserve(paletteCatalogStore_.palettes().size());
    for (const PaletteCatalogEntry& entry : paletteCatalogStore_.palettes())
    {
        responseView.push_back(PaletteCatalogEntry{
            .id = entry.id,
            .displayName = entry.displayName,
            .parameters = entry.parameters,
        });
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_catalog_json::PaletteCatalogSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Palette catalog response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpCatalogController::listStoppedPalettes() const
{
    const std::vector<StoppedPaletteRecord> responseView = paletteCatalogStore_.stoppedPalettes();

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_catalog_json::StoppedPaletteListSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Stopped palette list response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpCatalogController::getStoppedPalette(std::string_view paletteId) const
{
    if (paletteId.empty())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Query parameter 'paletteId' is required");
    }

    const std::optional<StoppedPaletteRecord> record = paletteCatalogStore_.findStoppedPalette(paletteId);
    if (!record.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Stopped palette was not found");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_catalog_json::StoppedPaletteItemSpec>(*record, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Stopped palette response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpCatalogController::upsertStoppedPalette(JsonDocument&& body) const
{
    const auto request = deserializeBody<StoppedPaletteRecord, http_catalog_json::StoppedPaletteMutationRequestSpec>(
        body.as<JsonVariantConst>());
    if (!request.has_value() || request->id.empty() || request->displayName.empty() || request->stops.empty())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Fields 'id', 'displayName', and 'stops' are required");
    }

    if (!paletteCatalogStore_.upsertStoppedPalette(request->id, request->displayName, request->stops))
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Stopped palette could not be persisted");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_catalog_json::StoppedPaletteIdSpec>(request->id, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Stopped palette mutation response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpCatalogController::removeStoppedPalette(std::string_view paletteId) const
{
    if (paletteId.empty())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Query parameter 'paletteId' is required");
    }

    if (!paletteCatalogStore_.findStoppedPalette(paletteId).has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Stopped palette was not found");
    }

    if (!paletteCatalogStore_.removeStoppedPalette(paletteId))
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Stopped palette could not be removed");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_catalog_json::StoppedPaletteIdSpec>(std::string(paletteId), response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Stopped palette removal response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpCatalogController::getHomepagePaletteIds() const
{
    std::vector<std::string> responseView;
    const std::span<const std::string> paletteIds = paletteCatalogStore_.homepagePaletteIds();
    responseView.assign(paletteIds.begin(), paletteIds.end());

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_catalog_json::HomepagePaletteCurationSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Homepage palette curation response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpCatalogController::setHomepagePaletteIds(JsonDocument&& body) const
{
    const auto request = deserializeBody<http_catalog_json::HomepagePaletteCurationRequest,
                                         http_catalog_json::HomepagePaletteCurationRequestSpec>(
        body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Request body must be a valid HomepagePaletteCurationRequest payload");
    }

    std::vector<std::string> paletteIds = request->paletteIds;
    for (const std::string& paletteId : paletteIds)
    {
        if (paletteId.empty())
        {
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                                   "Field 'paletteIds' must not contain empty ids");
        }
    }

    if (!paletteCatalogStore_.setHomepagePaletteIds(std::move(paletteIds)))
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Homepage palette curation could not be persisted");
    }

    return getHomepagePaletteIds();
}

bool HttpCatalogController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/effects", GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                                             { return this->getEffects(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/palettes", GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                                              { return this->getPalettes(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/palettes/library",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->listStoppedPalettes(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/palettes/library/item",
            GetWithParams{
                [this](HttpRequestContext& context, RouteParameters&&) -> lumalink::http::handlers::HandlerResult
                { return this->getStoppedPalette(queryValue(context, "paletteId")); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/palettes/library/item",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->upsertStoppedPalette(std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/palettes/library/item",
            GetWithParams{
                [this](HttpRequestContext& context, RouteParameters&&) -> lumalink::http::handlers::HandlerResult
                { return this->removeStoppedPalette(queryValue(context, "paletteId")); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/palettes/curation/homepage",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->getHomepagePaletteIds(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/palettes/curation/homepage",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->setHomepagePaletteIds(std::move(body)); }})
        .allowMethods("PUT");

    return true;
}

bool HttpCatalogController::registerOpenApi(http::openapi::OpenApiBuilder* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    const bool schemasOk = registerCatalogOpenApiSchemas(*accessor);

    JsonDocument effectsDoc;
    JsonObject effectsRoot = effectsDoc.to<JsonObject>();
    JsonObject effectsGet = effectsRoot["get"].to<JsonObject>();
    effectsGet["operationId"] = "getEffectCatalog";
    effectsGet["summary"] = "Get effect catalog.";
    http_openapi_support::addJsonResponse(effectsGet, "200", "Effect catalog response.", "EffectCatalog");

    JsonDocument palettesDoc;
    JsonObject palettesRoot = palettesDoc.to<JsonObject>();
    JsonObject palettesGet = palettesRoot["get"].to<JsonObject>();
    palettesGet["operationId"] = "getPaletteCatalog";
    palettesGet["summary"] = "Get palette catalog.";
    http_openapi_support::addJsonResponse(palettesGet, "200", "Palette catalog response.", "PaletteCatalog");

    JsonDocument paletteLibraryDoc;
    JsonObject paletteLibraryRoot = paletteLibraryDoc.to<JsonObject>();
    JsonObject paletteLibraryGet = paletteLibraryRoot["get"].to<JsonObject>();
    paletteLibraryGet["operationId"] = "listStoppedPalettes";
    paletteLibraryGet["summary"] = "List persisted stopped palettes.";
    http_openapi_support::addJsonResponse(paletteLibraryGet, "200", "Stopped palette library response.",
                                          "StoppedPaletteList");

    JsonDocument paletteLibraryItemDoc;
    JsonObject paletteLibraryItemRoot = paletteLibraryItemDoc.to<JsonObject>();
    JsonObject paletteLibraryItemGet = paletteLibraryItemRoot["get"].to<JsonObject>();
    paletteLibraryItemGet["operationId"] = "getStoppedPalette";
    paletteLibraryItemGet["summary"] = "Get a stopped palette by id.";
    JsonArray paletteLibraryItemGetParameters = paletteLibraryItemGet["parameters"].to<JsonArray>();
    JsonObject paletteIdParam = paletteLibraryItemGetParameters.add<JsonObject>();
    paletteIdParam["name"] = "paletteId";
    paletteIdParam["in"] = "query";
    paletteIdParam["required"] = true;
    paletteIdParam["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(paletteLibraryItemGet, "200", "Stopped palette response.",
                                          "StoppedPaletteRecord");
    http_openapi_support::addProblemResponse(paletteLibraryItemGet, "400", "Invalid stopped palette lookup request.");
    http_openapi_support::addProblemResponse(paletteLibraryItemGet, "404", "Stopped palette not found.");

    JsonObject paletteLibraryItemPut = paletteLibraryItemRoot["put"].to<JsonObject>();
    paletteLibraryItemPut["operationId"] = "upsertStoppedPalette";
    paletteLibraryItemPut["summary"] = "Create or update a stopped palette.";
    http_openapi_support::addJsonRequestBody(paletteLibraryItemPut, "StoppedPaletteMutationRequest");
    http_openapi_support::addJsonResponse(paletteLibraryItemPut, "200", "Stopped palette mutation response.",
                                          "StoppedPaletteId");
    http_openapi_support::addProblemResponse(paletteLibraryItemPut, "400", "Invalid stopped palette mutation request.");
    http_openapi_support::addProblemResponse(paletteLibraryItemPut, "409", "Stopped palette mutation conflict.");

    JsonObject paletteLibraryItemDelete = paletteLibraryItemRoot["delete"].to<JsonObject>();
    paletteLibraryItemDelete["operationId"] = "removeStoppedPalette";
    paletteLibraryItemDelete["summary"] = "Remove a stopped palette.";
    JsonArray paletteLibraryItemDeleteParameters = paletteLibraryItemDelete["parameters"].to<JsonArray>();
    JsonObject deletePaletteIdParam = paletteLibraryItemDeleteParameters.add<JsonObject>();
    deletePaletteIdParam["name"] = "paletteId";
    deletePaletteIdParam["in"] = "query";
    deletePaletteIdParam["required"] = true;
    deletePaletteIdParam["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(paletteLibraryItemDelete, "200", "Stopped palette removal response.",
                                          "StoppedPaletteId");
    http_openapi_support::addProblemResponse(paletteLibraryItemDelete, "400",
                                             "Invalid stopped palette removal request.");
    http_openapi_support::addProblemResponse(paletteLibraryItemDelete, "404", "Stopped palette not found.");
    http_openapi_support::addProblemResponse(paletteLibraryItemDelete, "409", "Stopped palette removal conflict.");

    JsonDocument homepageDoc;
    JsonObject homepageRoot = homepageDoc.to<JsonObject>();
    JsonObject homepageGet = homepageRoot["get"].to<JsonObject>();
    homepageGet["operationId"] = "getHomepagePaletteCuration";
    homepageGet["summary"] = "Get homepage palette curation.";
    http_openapi_support::addJsonResponse(homepageGet, "200", "Homepage palette curation response.",
                                          "HomepagePaletteCuration");

    JsonObject homepagePut = homepageRoot["put"].to<JsonObject>();
    homepagePut["operationId"] = "setHomepagePaletteCuration";
    homepagePut["summary"] = "Set homepage palette curation.";
    http_openapi_support::addJsonRequestBody(homepagePut, "HomepagePaletteCurationRequest");
    http_openapi_support::addJsonResponse(homepagePut, "200", "Homepage palette curation response.",
                                          "HomepagePaletteCuration");
    http_openapi_support::addProblemResponse(homepagePut, "400", "Invalid homepage palette curation request.");
    http_openapi_support::addProblemResponse(homepagePut, "409", "Homepage palette curation conflict.");

    const bool effectsOk = accessor->registerRoute("/api/effects", effectsDoc);
    const bool palettesOk = accessor->registerRoute("/api/palettes", palettesDoc);
    const bool paletteLibraryOk = accessor->registerRoute("/api/palettes/library", paletteLibraryDoc);
    const bool paletteLibraryItemOk = accessor->registerRoute("/api/palettes/library/item", paletteLibraryItemDoc);
    const bool homepageOk = accessor->registerRoute("/api/palettes/curation/homepage", homepageDoc);
    return schemasOk && effectsOk && palettesOk && paletteLibraryOk && paletteLibraryItemOk && homepageOk;
}

} // namespace lumalink