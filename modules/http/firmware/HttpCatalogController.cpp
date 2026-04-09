#include "modules/http/firmware/HttpCatalogController.h"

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

[[nodiscard]] bool registerCatalogOpenApiSchemas(http::openapi::ModuleOpenApiBuilder& accessor)
{
    (void)accessor;
    return true;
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
    std::vector<render::EffectCatalogEntry> responseView;
    responseView.reserve(effects.size());

    for (const render::EffectRegistration& registration : effects)
    {
        responseView.push_back(render::EffectCatalogEntry{
            .id = registration.id,
            .displayName = registration.displayName,
            .sourceModule = registration.sourceModule,
            .description = registration.description,
            .tags = registration.tags,
            .parameters = registration.parameters,
        });
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<render::EffectCatalogSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Effect catalog response could not be serialized");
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
    const auto encoded = lumalink::json::serialize<PaletteCatalogSpec>(responseView, response);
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
    const auto encoded = lumalink::json::serialize<StoppedPaletteListSpec>(responseView, response);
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
    const auto encoded = lumalink::json::serialize<StoppedPaletteRecordSpec>(*record, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Stopped palette response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpCatalogController::upsertStoppedPalette(JsonDocument&& body) const
{
    const auto request =
        lumalink::json::deserialize<StoppedPaletteRecord, StoppedPaletteRecordSpec>(body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return parserErrorResponse(request.error());
    }

    if (request->id.empty() || request->displayName.empty() || request->stops.empty())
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
    const auto encoded = lumalink::json::serialize<StoppedPaletteIdSpec>(request->id, response);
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
    const auto encoded = lumalink::json::serialize<StoppedPaletteIdSpec>(std::string(paletteId), response);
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
    const auto encoded = lumalink::json::serialize<HomepagePaletteCurationSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Homepage palette curation response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpCatalogController::setHomepagePaletteIds(JsonDocument&& body) const
{
    const auto request =
        lumalink::json::deserialize<HomepagePaletteCurationRequest, HomepagePaletteCurationRequestSpec>(
            body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return parserErrorResponse(request.error());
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

bool HttpCatalogController::registerOpenApi(http::openapi::ModuleOpenApiBuilder* accessor) const
{
    (void)accessor;
    return true;
}

} // namespace lumalink