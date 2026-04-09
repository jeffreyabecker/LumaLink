#include "modules/http/firmware/CatalogController.h"

#include "modules/http/firmware/Common.h"

namespace lumalink::module::http
{

namespace
{

constexpr const char* EffectCatalogComponentName = "EffectCatalog";
constexpr const char* PaletteCatalogComponentName = "PaletteCatalog";
constexpr const char* StoppedPaletteListComponentName = "StoppedPaletteList";
constexpr const char* StoppedPaletteRecordComponentName = "StoppedPaletteRecord";
constexpr const char* StoppedPaletteIdComponentName = "StoppedPaletteId";
constexpr const char* HomepagePaletteCurationComponentName = "HomepagePaletteCuration";
constexpr const char* HomepagePaletteCurationRequestComponentName = "HomepagePaletteCurationRequest";

} // namespace

CatalogController::CatalogController(const EffectManager& effectManager, PaletteCatalogStore& paletteCatalogStore)
    : effectManager_(effectManager), paletteCatalogStore_(paletteCatalogStore)
{
}

HandlerResult CatalogController::getEffects(HttpRequestContext& context) const
{
    (void)context;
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
        return problemResponse(HttpStatus::Conflict(), "conflict", "Effect catalog response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::getPalettes(HttpRequestContext& context) const
{
    (void)context;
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
        return problemResponse(HttpStatus::Conflict(), "conflict", "Palette catalog response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::listStoppedPalettes(HttpRequestContext& context) const
{
    (void)context;
    const std::vector<StoppedPaletteRecord> responseView = paletteCatalogStore_.stoppedPalettes();

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<StoppedPaletteListSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict",
                               "Stopped palette list response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::getStoppedPalette(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const auto paletteId = routeParam(params, "paletteId");
    if (!paletteId.has_value())
    {
        return problemResponse(paletteId.error().first, paletteId.error().second);
    }

    const std::optional<StoppedPaletteRecord> record = paletteCatalogStore_.findStoppedPalette(*paletteId);
    if (!record.has_value())
    {
        return problemResponse(HttpStatus::NotFound(), "not_found", "Stopped palette was not found");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<StoppedPaletteRecordSpec>(*record, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Stopped palette response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::upsertStoppedPalette(HttpRequestContext& context, RouteParameters&& params,
                                                      JsonDocument&& body) const
{
    (void)context;
    const auto paletteId = routeParam(params, "paletteId");
    if (!paletteId.has_value())
    {
        return problemResponse(paletteId.error().first, paletteId.error().second);
    }

    const auto request =
        lumalink::json::deserialize<StoppedPaletteRecord, StoppedPaletteRecordSpec>(body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return parserErrorResponse(request.error());
    }

    if (request->displayName.empty() || request->stops.empty())
    {
        return problemResponse(HttpStatus::BadRequest(), "invalid_request",
                               "Fields 'displayName' and 'stops' are required");
    }

    if (!request->id.empty() && request->id != *paletteId)
    {
        return problemResponse(HttpStatus::BadRequest(), "invalid_request",
                               "Body field 'id' must match route parameter 'paletteId'");
    }

    if (!paletteCatalogStore_.upsertStoppedPalette(*paletteId, request->displayName, request->stops))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Stopped palette could not be persisted");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<StoppedPaletteIdSpec>(*paletteId, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict",
                               "Stopped palette mutation response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::removeStoppedPalette(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const auto paletteId = routeParam(params, "paletteId");
    if (!paletteId.has_value())
    {
        return problemResponse(paletteId.error().first, paletteId.error().second);
    }

    if (!paletteCatalogStore_.findStoppedPalette(*paletteId).has_value())
    {
        return problemResponse(HttpStatus::NotFound(), "not_found", "Stopped palette was not found");
    }

    if (!paletteCatalogStore_.removeStoppedPalette(*paletteId))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Stopped palette could not be removed");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<StoppedPaletteIdSpec>(*paletteId, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict",
                               "Stopped palette removal response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::getHomepagePaletteIds(HttpRequestContext& context) const
{
    (void)context;
    std::vector<std::string> responseView;
    const std::span<const std::string> paletteIds = paletteCatalogStore_.homepagePaletteIds();
    responseView.assign(paletteIds.begin(), paletteIds.end());

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<HomepagePaletteCurationSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict",
                               "Homepage palette curation response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::setHomepagePaletteIds(HttpRequestContext& context, JsonDocument&& body) const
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
            return problemResponse(HttpStatus::BadRequest(), "invalid_request",
                                   "Field 'paletteIds' must not contain empty ids");
        }
    }

    if (!paletteCatalogStore_.setHomepagePaletteIds(std::move(paletteIds)))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Homepage palette curation could not be persisted");
    }

    return getHomepagePaletteIds(context);
}

bool CatalogController::setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* accessor)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/effects",
            WithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return this->getEffects(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/palettes",
            WithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return this->getPalettes(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>("/api/palettes/saved",
                                                  WithoutParams{[this](HttpRequestContext& context) -> HandlerResult
                                                                { return this->listStoppedPalettes(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/palettes/saved/:paletteId"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return this->getStoppedPalette(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/palettes/saved/:paletteId"),
            BodyWithParams{
                [this](HttpRequestContext& context, RouteParameters&& params, JsonDocument&& body) -> HandlerResult
                { return this->upsertStoppedPalette(context, std::move(params), std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/palettes/saved/:paletteId"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return this->removeStoppedPalette(context, std::move(params)); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>("/api/palettes-homepage",
                                                  WithoutParams{[this](HttpRequestContext& context) -> HandlerResult
                                                                { return this->getHomepagePaletteIds(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/palettes-homepage",
            BodyWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return this->setHomepagePaletteIds(context, std::move(body)); }})
        .allowMethods("PUT");

    if (accessor == nullptr)
    {
        return true;
    }

    if (!accessor->registerSchemaComponent<render::EffectCatalogSpec>(EffectCatalogComponentName) ||
        !accessor->registerSchemaComponent<PaletteCatalogSpec>(PaletteCatalogComponentName) ||
        !accessor->registerSchemaComponent<StoppedPaletteListSpec>(StoppedPaletteListComponentName) ||
        !accessor->registerSchemaComponent<StoppedPaletteRecordSpec>(StoppedPaletteRecordComponentName) ||
        !accessor->registerSchemaComponent<StoppedPaletteIdSpec>(StoppedPaletteIdComponentName) ||
        !accessor->registerSchemaComponent<HomepagePaletteCurationSpec>(HomepagePaletteCurationComponentName) ||
        !accessor->registerSchemaComponent<HomepagePaletteCurationRequestSpec>(
            HomepagePaletteCurationRequestComponentName))
    {
        return false;
    }

    accessor->addRoute("/api/effects",
                       [](openapi::RouteBuilder& builder)
                       {
                           builder.get()
                               .operationId("getEffectCatalog")
                               .summary("List effect catalog entries")
                               .description("Returns the registered effect catalog exposed by the runtime.")
                               .jsonComponentResponse(HttpStatus::Ok(), EffectCatalogComponentName,
                                                      "Effect catalog entries.");
                       });

    accessor->addRoute("/api/palettes",
                       [](openapi::RouteBuilder& builder)
                       {
                           builder.get()
                               .operationId("getPaletteCatalog")
                               .summary("List palette catalog entries")
                               .description("Returns the palette catalog exposed by the runtime.")
                               .jsonComponentResponse(HttpStatus::Ok(), PaletteCatalogComponentName,
                                                      "Palette catalog entries.");
                       });

    accessor->addRoute("/api/palettes/saved",
                       [](openapi::RouteBuilder& builder)
                       {
                           builder.get()
                               .operationId("listStoppedPalettes")
                               .summary("List saved palettes")
                               .description("Lists persisted saved palette records.")
                               .jsonComponentResponse(HttpStatus::Ok(), StoppedPaletteListComponentName,
                                                      "Saved palettes.");
                       });

    accessor->addRoute(
        "/api/palettes/saved/{paletteId}",
        [](openapi::RouteBuilder& builder)
        {
            builder.get()
                .operationId("getStoppedPalette")
                .summary("Get a saved palette")
                .description("Returns a persisted saved palette by id.")
                .parameter("paletteId", "path", "string", true, "Saved palette id.")
                .jsonComponentResponse(HttpStatus::Ok(), StoppedPaletteRecordComponentName, "Saved palette.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::NotFound(), "Saved palette was not found.");

            builder.put()
                .operationId("upsertStoppedPalette")
                .summary("Store a saved palette")
                .description("Creates or updates a persisted saved palette at the provided id.")
                .parameter("paletteId", "path", "string", true, "Saved palette id.")
                .jsonComponentRequestBody(StoppedPaletteRecordComponentName)
                .jsonComponentResponse(HttpStatus::Ok(), StoppedPaletteIdComponentName, "Stored palette id.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::BadRequest(), "Saved palette request was invalid.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::Conflict(), "Saved palette could not be persisted.");

            builder.del()
                .operationId("removeStoppedPalette")
                .summary("Remove a saved palette")
                .description("Removes a persisted saved palette by id.")
                .parameter("paletteId", "path", "string", true, "Saved palette id.")
                .jsonComponentResponse(HttpStatus::Ok(), StoppedPaletteIdComponentName, "Removed palette id.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::NotFound(), "Saved palette was not found.");
        });

    accessor->addRoute(
        "/api/palettes-homepage",
        [](openapi::RouteBuilder& builder)
        {
            builder.get()
                .operationId("getHomepagePaletteCuration")
                .summary("Get homepage palette curation")
                .description("Returns the ordered palette ids curated for homepage display.")
                .jsonComponentResponse(HttpStatus::Ok(), HomepagePaletteCurationComponentName, "Homepage palette ids.");

            builder.put()
                .operationId("setHomepagePaletteCuration")
                .summary("Set homepage palette curation")
                .description("Replaces the ordered homepage palette ids.")
                .jsonComponentRequestBody(HomepagePaletteCurationRequestComponentName)
                .jsonComponentResponse(HttpStatus::Ok(), HomepagePaletteCurationComponentName,
                                       "Updated homepage palette ids.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::BadRequest(), "Homepage palette ids were invalid.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::Conflict(),
                                                   "Homepage palette curation could not be persisted.");
        });

    return true;
}

} // namespace lumalink::module::http