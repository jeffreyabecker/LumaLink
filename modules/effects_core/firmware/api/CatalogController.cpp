#include "modules/effects_core/firmware/api/CatalogController.h"

#include "modules/http/firmware/HttpBuild.h"
#include "modules/http/firmware/Common.h"

#include "modules/effects_core/firmware/CatalogSpecs.h"

namespace lumalink::module::http
{

namespace
{

constexpr const char* EffectCatalogComponentName = "EffectCatalog";
constexpr const char* PaletteCatalogComponentName = "PaletteCatalog";
constexpr const char* PaletteCatalogEntryComponentName = "PaletteCatalogEntry";
constexpr const char* PaletteIdComponentName = "PaletteId";
constexpr const char* HomepagePaletteCurationComponentName = "HomepagePaletteCuration";
constexpr const char* HomepagePaletteCurationRequestComponentName = "HomepagePaletteCurationRequest";

} // namespace

CatalogController::CatalogController(lumalink::effects::CatalogManager& catalogManager)
    : catalogManager_(catalogManager)
{
}

HandlerResult CatalogController::getEffects(HttpRequestContext& context) const
{
    (void)context;
    const std::span<const lumalink::effects::EffectRegistration> effects = catalogManager_.effects();
    std::vector<lumalink::effects::EffectRegistration> responseView(effects.begin(), effects.end());

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<lumalink::effects::EffectCatalogSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Effect catalog response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::getPalettes(HttpRequestContext& context) const
{
    (void)context;
    const std::vector<lumalink::effects::PaletteRegistration> responseView = catalogManager_.palettes();

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<lumalink::effects::PaletteCatalogSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Palette catalog response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::upsertPalette(HttpRequestContext& context, RouteParameters&& params,
                                               JsonDocument&& body) const
{
    (void)context;
    const auto paletteId = routeParam(params, "paletteId");
    if (!paletteId.has_value())
    {
        return problemResponse(paletteId.error().first, paletteId.error().second);
    }

    const auto request =
        lumalink::json::deserialize<lumalink::effects::PaletteRegistration,
                                    lumalink::effects::StoppedPaletteRegistrationSpec>(body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return parserErrorResponse(request.error());
    }

    if (request->kind != lumalink::effects::PaletteKind::Stopped)
    {
        return problemResponse(HttpStatus::BadRequest(), "invalid_request", "Field 'kind' must be 'stopped'");
    }

    if (!request->id.empty() && request->id != *paletteId)
    {
        return problemResponse(HttpStatus::BadRequest(), "invalid_request",
                               "Body field 'id' must match route parameter 'paletteId'");
    }

    if (!catalogManager_.upsertPalette(*paletteId, request->displayName, *request->stops))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Stopped palette could not be persisted");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<lumalink::effects::PaletteIdSpec>(*paletteId, response);
    if (!encoded.has_value())
    {
        return problemResponse(HttpStatus::Conflict(), "conflict",
                               "Stopped palette mutation response could not be serialized");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

HandlerResult CatalogController::removePalette(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const auto paletteId = routeParam(params, "paletteId");
    if (!paletteId.has_value())
    {
        return problemResponse(paletteId.error().first, paletteId.error().second);
    }

    const std::optional<lumalink::effects::PaletteRegistration> palette = catalogManager_.findPalette(*paletteId);
    if (!palette.has_value() || palette->kind != lumalink::effects::PaletteKind::Stopped)
    {
        return problemResponse(HttpStatus::NotFound(), "not_found", "Stopped palette was not found");
    }

    if (!catalogManager_.removePalette(*paletteId))
    {
        return problemResponse(HttpStatus::Conflict(), "conflict", "Stopped palette could not be removed");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<lumalink::effects::PaletteIdSpec>(*paletteId, response);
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
    const std::vector<std::string> responseView = catalogManager_.homepagePaletteIds();

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<lumalink::effects::HomepagePaletteCurationSpec>(responseView, response);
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

    if (!catalogManager_.setHomepagePaletteIds(request->paletteIds))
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
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/palettes/:paletteId"),
            BodyWithParams{
                [this](HttpRequestContext& context, RouteParameters&& params, JsonDocument&& body) -> HandlerResult
                { return this->upsertPalette(context, std::move(params), std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/palettes/:paletteId"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return this->removePalette(context, std::move(params)); }})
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

    if constexpr (!HttpOpenApiEnabled)
    {
        return true;
    }

    if (accessor == nullptr)
    {
        return true;
    }

    if (!accessor->registerSchemaComponent<lumalink::effects::EffectCatalogSpec>(EffectCatalogComponentName) ||
        !accessor->registerSchemaComponent<lumalink::effects::PaletteRegistrationSpec>(
            PaletteCatalogEntryComponentName) ||
        !accessor->registerSchemaComponent<lumalink::effects::PaletteCatalogSpec>(PaletteCatalogComponentName) ||
        !accessor->registerSchemaComponent<lumalink::effects::PaletteIdSpec>(PaletteIdComponentName) ||
        !accessor->registerSchemaComponent<lumalink::effects::HomepagePaletteCurationSpec>(
            HomepagePaletteCurationComponentName) ||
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

    accessor->addRoute(
        "/api/palettes/{paletteId}",
        [](openapi::RouteBuilder& builder)
        {
            builder.put()
                .operationId("upsertPalette")
                .summary("Store a saved palette")
                .description("Creates or updates a persisted saved palette at the provided id.")
                .parameter("paletteId", "path", "string", true, "Saved palette id.")
                .jsonComponentRequestBody(PaletteCatalogEntryComponentName)
                .jsonComponentResponse(HttpStatus::Ok(), PaletteIdComponentName, "Stored palette id.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::BadRequest(), "Saved palette request was invalid.")
                .jsonResponse<ProblemResponseSpec>(HttpStatus::Conflict(), "Saved palette could not be persisted.");

            builder.del()
                .operationId("removePalette")
                .summary("Remove a saved palette")
                .description("Removes a persisted saved palette by id.")
                .parameter("paletteId", "path", "string", true, "Saved palette id.")
                .jsonComponentResponse(HttpStatus::Ok(), PaletteIdComponentName, "Removed palette id.")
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