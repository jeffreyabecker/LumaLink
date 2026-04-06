#include "modules/http/firmware/HttpCatalogController.h"

#include "modules/http/firmware/HttpCommonSerialization.h"
#include "modules/http/firmware/HttpOpenApiSupport.h"

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using GetWithoutParams = HttpServerAdvanced::GetRequest::InvocationWithoutParams;

using namespace HttpCommonSerialization;

} // namespace

HttpCatalogController::HttpCatalogController(const EffectManager& effectManager,
                                             const PaletteCatalogStore& paletteCatalogStore)
    : effectManager_(effectManager), paletteCatalogStore_(paletteCatalogStore)
{
}

HttpServerAdvanced::HandlerResult HttpCatalogController::getEffects() const
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    const std::span<const Render::EffectRegistration> effects = effectManager_.registrations();
    root["stateVersion"] = effects.size();
    root["catalogVersion"] = effects.size();

    JsonArray effectsJson = root["effects"].to<JsonArray>();
    for (const Render::EffectRegistration& registration : effects)
    {
        JsonObject effect = effectsJson.add<JsonObject>();
        effect["id"] = registration.id;
        effect["displayName"] = registration.displayName;
        effect["sourceModule"] = registration.sourceModule;
        effect["description"] = registration.description;
        effect["tags"] = registration.tags;
        JsonArray parameters = effect["parameters"].to<JsonArray>();
        for (const Render::EffectParameterDescriptor& parameter : registration.parameters)
        {
            JsonObject parameterJson = parameters.add<JsonObject>();
            writeEffectParameterDescriptor(parameterJson, parameter);
        }
    }

    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpCatalogController::getPalettes() const
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = paletteCatalogStore_.catalogVersion();

    JsonArray palettes = root["palettes"].to<JsonArray>();
    for (const PaletteCatalogEntry& entry : paletteCatalogStore_.palettes())
    {
        JsonObject palette = palettes.add<JsonObject>();
        palette["id"] = entry.id;
        palette["displayName"] = entry.displayName;
        JsonArray parameters = palette["parameters"].to<JsonArray>();
        for (const Render::EffectParameterDescriptor& parameter : entry.parameters)
        {
            JsonObject parameterJson = parameters.add<JsonObject>();
            writeEffectParameterDescriptor(parameterJson, parameter);
        }
    }

    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

bool HttpCatalogController::registerRoutes(HttpServerConfig& httpConfig)
{
    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/effects",
                                            GetWithoutParams([this](HttpRequestContext&) { return getEffects(); }))
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/palettes",
                                            GetWithoutParams([this](HttpRequestContext&) { return getPalettes(); }))
        .allowMethods("GET");

    return true;
}

bool HttpCatalogController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    const bool schemasOk =
        HttpOpenApiSupport::registerCommonSchemas(*accessor) && HttpOpenApiSupport::registerCatalogSchemas(*accessor);

    JsonDocument effectsDoc;
    JsonObject effectsRoot = effectsDoc.to<JsonObject>();
    JsonObject effectsGet = effectsRoot["get"].to<JsonObject>();
    effectsGet["operationId"] = "getEffectCatalog";
    effectsGet["summary"] = "Get effect catalog.";
    HttpOpenApiSupport::addJsonResponse(effectsGet, "200", "Effect catalog response.", "EffectCatalogResponse");

    JsonDocument palettesDoc;
    JsonObject palettesRoot = palettesDoc.to<JsonObject>();
    JsonObject palettesGet = palettesRoot["get"].to<JsonObject>();
    palettesGet["operationId"] = "getPaletteCatalog";
    palettesGet["summary"] = "Get palette catalog.";
    HttpOpenApiSupport::addJsonResponse(palettesGet, "200", "Palette catalog response.", "PaletteCatalogResponse");

    const bool effectsOk = accessor->registerRoute("/api/effects", effectsDoc);
    const bool palettesOk = accessor->registerRoute("/api/palettes", palettesDoc);
    return schemasOk && effectsOk && palettesOk;
}

} // namespace PicoLED