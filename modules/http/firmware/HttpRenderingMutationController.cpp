#include "modules/http/firmware/HttpRenderingMutationController.h"

#include <optional>
#include <string>
#include <vector>

#include "modules/http/firmware/HttpOpenApiSupport.h"
#include "modules/http/firmware/HttpRenderingOpenApi.h"
#include "modules/http/firmware/HttpRenderingSerialization.h"
#include "render/OutputJson.h"

#include <httpadv/v1/routing/HandlerMatcher.h>

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using ParameterizedUri = httpadv::v1::routing::ParameterizedUri;
using RouteParameters = httpadv::v1::handlers::RouteParameters;
using GetWithoutParams = HttpServerAdvanced::GetRequest::InvocationWithoutParams;
using JsonWithoutParams = HttpServerAdvanced::Json::InvocationWithoutParams;

using namespace HttpRenderingSerialization;

[[nodiscard]] HttpServerAdvanced::HandlerResult missingSegmentStateResponse(std::string_view message)
{
    return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found", std::string(message));
}

[[nodiscard]] HttpServerAdvanced::HandlerResult serviceMutationResponse(const HttpRenderingMutationResult& result,
                                                                        std::string_view notFoundMessage,
                                                                        std::string_view conflictMessage)
{
    switch (result.outcome)
    {
        case HttpRenderingMutationOutcome::Created:
            return mutationResponse("created", result.stateVersion, result.previousStateVersion);
        case HttpRenderingMutationOutcome::Updated:
            return mutationResponse("updated", result.stateVersion, result.previousStateVersion);
        case HttpRenderingMutationOutcome::Deleted:
            return mutationResponse("deleted", result.stateVersion, result.previousStateVersion);
        case HttpRenderingMutationOutcome::Applied:
            return mutationResponse("applied", result.stateVersion, result.previousStateVersion);
        case HttpRenderingMutationOutcome::Discarded:
            return mutationResponse("discarded", result.stateVersion, result.previousStateVersion);
        case HttpRenderingMutationOutcome::NoChange:
            return mutationResponse("noChange", result.stateVersion, result.previousStateVersion);
        case HttpRenderingMutationOutcome::NotFound:
            return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                                   std::string(notFoundMessage));
        case HttpRenderingMutationOutcome::Conflict:
            return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                   std::string(conflictMessage));
    }

    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict", std::string(conflictMessage));
}

} // namespace

HttpRenderingMutationController::HttpRenderingMutationController(const HttpRenderingMutationService& service)
    : service_(service)
{
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::deleteOutput(std::string_view outputKey) const
{
    return serviceMutationResponse(service_.deleteOutput(outputKey), "Requested output definition was not found",
                                   "Output definition could not be removed by the rendering manager");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::upsertOutput(JsonDocument&& body) const
{
    OutputDefinition output;
    std::string error;
    if (!parseOutputDefinitionRequest(body, output, error))
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    return serviceMutationResponse(service_.upsertOutput(std::move(output)),
                                   "Requested output definition was not found",
                                   "Output definition was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult
HttpRenderingMutationController::deleteSegmentDefinition(std::string_view segmentKey) const
{
    return serviceMutationResponse(service_.deleteSegmentDefinition(segmentKey),
                                   "Requested segment definition was not found",
                                   "Segment definition could not be removed by the rendering manager");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::upsertSegmentDefinition(JsonDocument&& body) const
{
    SegmentDefinitionConfig segment;
    std::string error;
    if (!parseSegmentDefinitionRequest(body, segment, error))
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    return serviceMutationResponse(service_.upsertSegmentDefinition(std::move(segment)),
                                   "Requested segment definition was not found",
                                   "Segment definition was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::upsertSegmentState(std::string_view segmentKey) const
{
    return serviceMutationResponse(service_.upsertSegmentState(segmentKey),
                                   "Requested segment key is not defined in the current rendering topology",
                                   "Segment-state upsert was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::deleteSegmentState(std::string_view segmentKey) const
{
    return serviceMutationResponse(service_.deleteSegmentState(segmentKey),
                                   "Requested segment key is not defined in the current rendering topology",
                                   "Segment-state removal was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::updateSegmentRenderMode(std::string_view segmentKey,
                                                                                           JsonDocument&& body) const
{
    SegmentRenderMode renderMode;
    const std::string_view renderModeValue = body["renderMode"] | "";
    if (!tryParseSegmentRenderMode(renderModeValue, renderMode))
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'renderMode' must be one of off, effect, or external");
    }

    const HttpRenderingMutationResult result = service_.updateSegmentRenderMode(segmentKey, renderMode);
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Segment state must exist before its render mode can be changed");
    }

    return serviceMutationResponse(result, "Segment state must exist before its render mode can be changed",
                                   "Render mode update was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::updateSegmentEnabled(std::string_view segmentKey,
                                                                                        JsonDocument&& body) const
{
    if (body["enabled"].isNull())
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'enabled' is required");
    }

    const HttpRenderingMutationResult result = service_.updateSegmentEnabled(segmentKey, body["enabled"] | false);
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Segment state must exist before its enabled state can be changed");
    }

    return serviceMutationResponse(result, "Segment state must exist before its enabled state can be changed",
                                   "Enabled-state update was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::updateSegmentPalette(std::string_view segmentKey,
                                                                                        JsonDocument&& body) const
{
    const std::string paletteSource = body["paletteSource"] | "";
    if (paletteSource.empty())
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'paletteSource' is required");
    }

    std::vector<RenderPaletteParameterDto> paletteParameters;
    JsonArrayConst parameters = body["paletteParameters"].as<JsonArrayConst>();
    paletteParameters.reserve(parameters.size());
    for (JsonVariantConst parameterValue : parameters)
    {
        RenderPaletteParameterDto parameter;
        if (!parseNamedValue(parameterValue.as<JsonObjectConst>(), parameter))
        {
            return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                   "Palette parameters must contain 'id' and 'value'");
        }

        paletteParameters.push_back(std::move(parameter));
    }

    const HttpRenderingMutationResult result =
        service_.updateSegmentPalette(segmentKey, paletteSource, std::move(paletteParameters));
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Segment state must exist before its palette can be changed");
    }

    return serviceMutationResponse(result, "Segment state must exist before its palette can be changed",
                                   "Palette update was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::updateSegmentDisplay(std::string_view segmentKey,
                                                                                        JsonDocument&& body) const
{
    std::vector<Color> colors;
    std::string error;
    if (!parseDisplayColorsRequest(body, colors, error))
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    const HttpRenderingMutationResult result = service_.updateSegmentDisplay(segmentKey, std::move(colors));
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Segment state must exist before direct display can be written");
    }

    return serviceMutationResponse(result, "Segment state must exist before direct display can be written",
                                   "Direct display update was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult
HttpRenderingMutationController::replaceSegmentEffectStages(std::string_view segmentKey, JsonDocument&& body) const
{
    std::vector<ConfiguredRenderEffectStage> effectStages;
    JsonArrayConst stages = body["effectStages"].as<JsonArrayConst>();
    effectStages.reserve(stages.size());
    for (JsonVariantConst stageValue : stages)
    {
        ConfiguredRenderEffectStage stage;
        if (!parseEffectStage(stageValue.as<JsonObjectConst>(), stage))
        {
            return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                   "Each effect stage must contain 'effectId' and valid parameters");
        }

        effectStages.push_back(std::move(stage));
    }

    const HttpRenderingMutationResult result = service_.replaceSegmentEffectStages(segmentKey, std::move(effectStages));
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Segment state must exist before its effect stages can be replaced");
    }

    return serviceMutationResponse(result, "Segment state must exist before its effect stages can be replaced",
                                   "Effect-stage replacement was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult
HttpRenderingMutationController::deleteSegmentEffectStage(std::string_view segmentKey,
                                                          std::string_view stageIndexValue) const
{
    const std::optional<uint32_t> stageIndex = parseUint32(stageIndexValue);
    if (!stageIndex.has_value())
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Route parameter 'stageIndex' must be an unsigned integer");
    }

    const HttpRenderingMutationResult result = service_.deleteSegmentEffectStage(segmentKey, *stageIndex);
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Segment state must exist before an effect stage can be removed");
    }

    return serviceMutationResponse(result, "Segment state must exist before an effect stage can be removed",
                                   "Effect-stage removal was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult
HttpRenderingMutationController::updateSegmentEffectStage(std::string_view segmentKey, std::string_view stageIndexValue,
                                                          JsonDocument&& body) const
{
    const std::optional<uint32_t> stageIndex = parseUint32(stageIndexValue);
    if (!stageIndex.has_value())
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Route parameter 'stageIndex' must be an unsigned integer");
    }

    ConfiguredRenderEffectStage effectStage;
    if (!parseEffectStage(body["effectStage"].as<JsonObjectConst>(), effectStage))
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'effectStage' is required and must be valid");
    }

    const HttpRenderingMutationResult result =
        service_.updateSegmentEffectStage(segmentKey, *stageIndex, std::move(effectStage));
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Segment state must exist before an effect stage can be changed");
    }

    return serviceMutationResponse(result, "Segment state must exist before an effect stage can be changed",
                                   "Effect-stage update was rejected by the rendering manager");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::applyDraft() const
{
    return serviceMutationResponse(service_.applyDraft(), "Rendering draft could not be applied",
                                   "Rendering draft could not be applied");
}

HttpServerAdvanced::HandlerResult HttpRenderingMutationController::discardDraft() const
{
    return serviceMutationResponse(service_.discardDraft(), "Rendering draft could not be discarded",
                                   "Rendering draft could not be discarded");
}

bool HttpRenderingMutationController::registerRoutes(HttpServerConfig& httpConfig)
{
    httpConfig
        .on<HttpServerAdvanced::GetRequest>(ParameterizedUri("/api/rendering/outputs/:outputKey"),
                                            [this](HttpRequestContext&, RouteParameters&& params)
                                            { return deleteOutput(params.at("outputKey")); })
        .allowMethods("DELETE");

    httpConfig
        .on<HttpServerAdvanced::Json>("/api/rendering/outputs",
                                      JsonWithoutParams([this](HttpRequestContext&, JsonDocument&& body)
                                                        { return upsertOutput(std::move(body)); }))
        .allowMethods("POST");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
                                            [this](HttpRequestContext&, RouteParameters&& params)
                                            { return deleteSegmentDefinition(params.at("segmentKey")); })
        .allowMethods("DELETE");

    httpConfig
        .on<HttpServerAdvanced::Json>("/api/rendering/segment-definitions",
                                      JsonWithoutParams([this](HttpRequestContext&, JsonDocument&& body)
                                                        { return upsertSegmentDefinition(std::move(body)); }))
        .allowMethods("POST");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(ParameterizedUri("/api/rendering/segment-states/:segmentKey"),
                                            [this](HttpRequestContext&, RouteParameters&& params)
                                            { return upsertSegmentState(params.at("segmentKey")); })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(ParameterizedUri("/api/rendering/segment-states/:segmentKey"),
                                            [this](HttpRequestContext&, RouteParameters&& params)
                                            { return deleteSegmentState(params.at("segmentKey")); })
        .allowMethods("DELETE");

    httpConfig
        .on<HttpServerAdvanced::Json>(ParameterizedUri("/api/rendering/segment-states/:segmentKey/render-mode"),
                                      [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
                                      { return updateSegmentRenderMode(params.at("segmentKey"), std::move(body)); })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::Json>(ParameterizedUri("/api/rendering/segment-states/:segmentKey/enabled"),
                                      [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
                                      { return updateSegmentEnabled(params.at("segmentKey"), std::move(body)); })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::Json>(ParameterizedUri("/api/rendering/segment-states/:segmentKey/palette"),
                                      [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
                                      { return updateSegmentPalette(params.at("segmentKey"), std::move(body)); })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::Json>(ParameterizedUri("/api/rendering/segment-states/:segmentKey/display"),
                                      [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
                                      { return updateSegmentDisplay(params.at("segmentKey"), std::move(body)); })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::Json>(ParameterizedUri("/api/rendering/segment-states/:segmentKey/effect-stages"),
                                      [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
                                      { return replaceSegmentEffectStages(params.at("segmentKey"), std::move(body)); })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/effect-stages/:stageIndex"),
            [this](HttpRequestContext&, RouteParameters&& params)
            { return deleteSegmentEffectStage(params.at("segmentKey"), params.at("stageIndex")); })
        .allowMethods("DELETE");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/effect-stages/:stageIndex"),
            [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
            { return updateSegmentEffectStage(params.at("segmentKey"), params.at("stageIndex"), std::move(body)); })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/rendering/draft/apply",
                                            GetWithoutParams([this](HttpRequestContext&) { return applyDraft(); }))
        .allowMethods("POST");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/rendering/draft/discard",
                                            GetWithoutParams([this](HttpRequestContext&) { return discardDraft(); }))
        .allowMethods("POST");

    return true;
}

bool HttpRenderingMutationController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    const bool schemasOk = HttpOpenApiSupport::registerCommonSchemas(*accessor) &&
                           registerRenderingOpenApiSchemas(*accessor);

    JsonDocument addOutputDoc;
    JsonObject addOutputRoot = addOutputDoc.to<JsonObject>();
    JsonObject addOutputPost = addOutputRoot["post"].to<JsonObject>();
    addOutputPost["operationId"] = "addRenderingOutput";
    HttpOpenApiSupport::addJsonRequestBody(addOutputPost, "OutputDefinitionRequest");
    HttpOpenApiSupport::addJsonResponse(addOutputPost, "200", "Rendering output mutation response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(addOutputPost, "400", "Invalid rendering output request.");
    HttpOpenApiSupport::addProblemResponse(addOutputPost, "409", "Rendering output mutation conflict.");

    JsonDocument removeOutputDoc;
    JsonObject removeOutputRoot = removeOutputDoc.to<JsonObject>();
    JsonObject removeOutputDelete = removeOutputRoot["delete"].to<JsonObject>();
    removeOutputDelete["operationId"] = "removeRenderingOutput";
    JsonArray removeOutputParameters = removeOutputDelete["parameters"].to<JsonArray>();
    JsonObject removeOutputKeyParameter = removeOutputParameters.add<JsonObject>();
    removeOutputKeyParameter["name"] = "outputKey";
    removeOutputKeyParameter["in"] = "path";
    removeOutputKeyParameter["required"] = true;
    removeOutputKeyParameter["schema"].to<JsonObject>()["type"] = "string";
    HttpOpenApiSupport::addJsonResponse(removeOutputDelete, "200", "Rendering output removal response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(removeOutputDelete, "404", "Rendering output not found.");
    HttpOpenApiSupport::addProblemResponse(removeOutputDelete, "409", "Rendering output removal conflict.");

    JsonDocument addSegmentDefinitionDoc;
    JsonObject addSegmentDefinitionRoot = addSegmentDefinitionDoc.to<JsonObject>();
    JsonObject addSegmentDefinitionPost = addSegmentDefinitionRoot["post"].to<JsonObject>();
    addSegmentDefinitionPost["operationId"] = "addRenderingSegmentDefinition";
    HttpOpenApiSupport::addJsonRequestBody(addSegmentDefinitionPost, "SegmentDefinitionRequest");
    HttpOpenApiSupport::addJsonResponse(addSegmentDefinitionPost, "200",
                                        "Rendering segment definition mutation response.", "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(addSegmentDefinitionPost, "400",
                                           "Invalid rendering segment definition request.");
    HttpOpenApiSupport::addProblemResponse(addSegmentDefinitionPost, "409", "Rendering segment definition conflict.");

    JsonDocument removeSegmentDefinitionDoc;
    JsonObject removeSegmentDefinitionRoot = removeSegmentDefinitionDoc.to<JsonObject>();
    JsonObject removeSegmentDefinitionDelete = removeSegmentDefinitionRoot["delete"].to<JsonObject>();
    removeSegmentDefinitionDelete["operationId"] = "removeRenderingSegmentDefinition";
    JsonArray removeSegmentDefinitionParameters = removeSegmentDefinitionDelete["parameters"].to<JsonArray>();
    JsonObject removeSegmentDefinitionKeyParameter = removeSegmentDefinitionParameters.add<JsonObject>();
    removeSegmentDefinitionKeyParameter["name"] = "segmentKey";
    removeSegmentDefinitionKeyParameter["in"] = "path";
    removeSegmentDefinitionKeyParameter["required"] = true;
    removeSegmentDefinitionKeyParameter["schema"].to<JsonObject>()["type"] = "string";
    HttpOpenApiSupport::addJsonResponse(removeSegmentDefinitionDelete, "200",
                                        "Rendering segment definition removal response.", "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(removeSegmentDefinitionDelete, "404",
                                           "Rendering segment definition not found.");
    HttpOpenApiSupport::addProblemResponse(removeSegmentDefinitionDelete, "409",
                                           "Rendering segment definition removal conflict.");

    JsonDocument upsertSegmentStateDoc;
    JsonObject upsertSegmentStateRoot = upsertSegmentStateDoc.to<JsonObject>();
    JsonObject upsertSegmentStatePut = upsertSegmentStateRoot["put"].to<JsonObject>();
    upsertSegmentStatePut["operationId"] = "upsertRenderingSegmentState";
    HttpOpenApiSupport::addJsonResponse(upsertSegmentStatePut, "200", "Rendering segment state mutation response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(upsertSegmentStatePut, "404", "Rendering segment state key not found.");
    HttpOpenApiSupport::addProblemResponse(upsertSegmentStatePut, "409", "Rendering segment state conflict.");

    JsonDocument removeSegmentStateDoc;
    JsonObject removeSegmentStateRoot = removeSegmentStateDoc.to<JsonObject>();
    JsonObject removeSegmentStateDelete = removeSegmentStateRoot["delete"].to<JsonObject>();
    removeSegmentStateDelete["operationId"] = "removeRenderingSegmentState";
    JsonArray segmentStateParameters = removeSegmentStateDelete["parameters"].to<JsonArray>();
    JsonObject segmentStateKeyParameter = segmentStateParameters.add<JsonObject>();
    segmentStateKeyParameter["name"] = "segmentKey";
    segmentStateKeyParameter["in"] = "path";
    segmentStateKeyParameter["required"] = true;
    segmentStateKeyParameter["schema"].to<JsonObject>()["type"] = "string";
    JsonArray upsertSegmentStateParameters = upsertSegmentStatePut["parameters"].to<JsonArray>();
    JsonObject upsertSegmentStateKeyParameter = upsertSegmentStateParameters.add<JsonObject>();
    upsertSegmentStateKeyParameter["name"] = "segmentKey";
    upsertSegmentStateKeyParameter["in"] = "path";
    upsertSegmentStateKeyParameter["required"] = true;
    upsertSegmentStateKeyParameter["schema"].to<JsonObject>()["type"] = "string";
    HttpOpenApiSupport::addJsonResponse(removeSegmentStateDelete, "200", "Rendering segment state removal response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(removeSegmentStateDelete, "404", "Rendering segment state not found.");
    HttpOpenApiSupport::addProblemResponse(removeSegmentStateDelete, "409",
                                           "Rendering segment state removal conflict.");

    JsonDocument renderModeDoc;
    JsonObject renderModeRoot = renderModeDoc.to<JsonObject>();
    JsonObject renderModePut = renderModeRoot["put"].to<JsonObject>();
    renderModePut["operationId"] = "setRenderingSegmentRenderMode";
    HttpOpenApiSupport::addJsonRequestBody(renderModePut, "SegmentRenderModeRequest");
    HttpOpenApiSupport::addJsonResponse(renderModePut, "200", "Rendering segment render-mode mutation response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(renderModePut, "400", "Invalid rendering segment render-mode request.");
    HttpOpenApiSupport::addProblemResponse(renderModePut, "404", "Rendering segment state not found.");
    HttpOpenApiSupport::addProblemResponse(renderModePut, "409", "Rendering segment render-mode conflict.");
    JsonArray renderModeParameters = renderModePut["parameters"].to<JsonArray>();
    JsonObject renderModeSegmentKeyParameter = renderModeParameters.add<JsonObject>();
    renderModeSegmentKeyParameter["name"] = "segmentKey";
    renderModeSegmentKeyParameter["in"] = "path";
    renderModeSegmentKeyParameter["required"] = true;
    renderModeSegmentKeyParameter["schema"].to<JsonObject>()["type"] = "string";

    JsonDocument enabledDoc;
    JsonObject enabledRoot = enabledDoc.to<JsonObject>();
    JsonObject enabledPut = enabledRoot["put"].to<JsonObject>();
    enabledPut["operationId"] = "setRenderingSegmentEnabled";
    HttpOpenApiSupport::addJsonRequestBody(enabledPut, "SegmentEnabledRequest");
    HttpOpenApiSupport::addJsonResponse(enabledPut, "200", "Rendering segment enabled mutation response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(enabledPut, "400", "Invalid rendering segment enabled request.");
    HttpOpenApiSupport::addProblemResponse(enabledPut, "404", "Rendering segment state not found.");
    HttpOpenApiSupport::addProblemResponse(enabledPut, "409", "Rendering segment enabled conflict.");
    JsonArray enabledParameters = enabledPut["parameters"].to<JsonArray>();
    JsonObject enabledSegmentKeyParameter = enabledParameters.add<JsonObject>();
    enabledSegmentKeyParameter["name"] = "segmentKey";
    enabledSegmentKeyParameter["in"] = "path";
    enabledSegmentKeyParameter["required"] = true;
    enabledSegmentKeyParameter["schema"].to<JsonObject>()["type"] = "string";

    JsonDocument paletteDoc;
    JsonObject paletteRoot = paletteDoc.to<JsonObject>();
    JsonObject palettePut = paletteRoot["put"].to<JsonObject>();
    palettePut["operationId"] = "setRenderingSegmentPalette";
    HttpOpenApiSupport::addJsonRequestBody(palettePut, "SegmentPaletteRequest");
    HttpOpenApiSupport::addJsonResponse(palettePut, "200", "Rendering segment palette mutation response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(palettePut, "400", "Invalid rendering segment palette request.");
    HttpOpenApiSupport::addProblemResponse(palettePut, "404", "Rendering segment state not found.");
    HttpOpenApiSupport::addProblemResponse(palettePut, "409", "Rendering segment palette conflict.");
    JsonArray paletteParameters = palettePut["parameters"].to<JsonArray>();
    JsonObject paletteSegmentKeyParameter = paletteParameters.add<JsonObject>();
    paletteSegmentKeyParameter["name"] = "segmentKey";
    paletteSegmentKeyParameter["in"] = "path";
    paletteSegmentKeyParameter["required"] = true;
    paletteSegmentKeyParameter["schema"].to<JsonObject>()["type"] = "string";

    JsonDocument displayDoc;
    JsonObject displayRoot = displayDoc.to<JsonObject>();
    JsonObject displayPut = displayRoot["put"].to<JsonObject>();
    displayPut["operationId"] = "setRenderingSegmentDisplay";
    HttpOpenApiSupport::addJsonRequestBody(displayPut, "SegmentDisplayRequest");
    HttpOpenApiSupport::addJsonResponse(displayPut, "200", "Rendering segment display mutation response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(displayPut, "400", "Invalid rendering segment display request.");
    HttpOpenApiSupport::addProblemResponse(displayPut, "404", "Rendering segment state not found.");
    HttpOpenApiSupport::addProblemResponse(displayPut, "409", "Rendering segment display conflict.");
    JsonArray displayParameters = displayPut["parameters"].to<JsonArray>();
    JsonObject displaySegmentKeyParameter = displayParameters.add<JsonObject>();
    displaySegmentKeyParameter["name"] = "segmentKey";
    displaySegmentKeyParameter["in"] = "path";
    displaySegmentKeyParameter["required"] = true;
    displaySegmentKeyParameter["schema"].to<JsonObject>()["type"] = "string";

    JsonDocument effectStagesDoc;
    JsonObject effectStagesRoot = effectStagesDoc.to<JsonObject>();
    JsonObject effectStagesPut = effectStagesRoot["put"].to<JsonObject>();
    effectStagesPut["operationId"] = "replaceRenderingSegmentEffectStages";
    HttpOpenApiSupport::addJsonRequestBody(effectStagesPut, "SegmentEffectStagesRequest");
    HttpOpenApiSupport::addJsonResponse(effectStagesPut, "200", "Rendering segment effect-stage mutation response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(effectStagesPut, "400", "Invalid rendering segment effect-stage request.");
    HttpOpenApiSupport::addProblemResponse(effectStagesPut, "404", "Rendering segment state not found.");
    HttpOpenApiSupport::addProblemResponse(effectStagesPut, "409", "Rendering segment effect-stage conflict.");
    JsonArray effectStagesParameters = effectStagesPut["parameters"].to<JsonArray>();
    JsonObject effectStagesSegmentKeyParameter = effectStagesParameters.add<JsonObject>();
    effectStagesSegmentKeyParameter["name"] = "segmentKey";
    effectStagesSegmentKeyParameter["in"] = "path";
    effectStagesSegmentKeyParameter["required"] = true;
    effectStagesSegmentKeyParameter["schema"].to<JsonObject>()["type"] = "string";

    JsonDocument effectStageItemDoc;
    JsonObject effectStageItemRoot = effectStageItemDoc.to<JsonObject>();
    JsonObject effectStageItemPut = effectStageItemRoot["put"].to<JsonObject>();
    effectStageItemPut["operationId"] = "setRenderingSegmentEffectStage";
    HttpOpenApiSupport::addJsonRequestBody(effectStageItemPut, "SegmentEffectStageRequest");
    HttpOpenApiSupport::addJsonResponse(effectStageItemPut, "200",
                                        "Rendering segment effect-stage item mutation response.", "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(effectStageItemPut, "400",
                                           "Invalid rendering segment effect-stage item request.");
    HttpOpenApiSupport::addProblemResponse(effectStageItemPut, "404", "Rendering segment state not found.");
    HttpOpenApiSupport::addProblemResponse(effectStageItemPut, "409", "Rendering segment effect-stage item conflict.");
    JsonArray effectStageItemPutParameters = effectStageItemPut["parameters"].to<JsonArray>();
    JsonObject effectStageItemPutSegmentKeyParameter = effectStageItemPutParameters.add<JsonObject>();
    effectStageItemPutSegmentKeyParameter["name"] = "segmentKey";
    effectStageItemPutSegmentKeyParameter["in"] = "path";
    effectStageItemPutSegmentKeyParameter["required"] = true;
    effectStageItemPutSegmentKeyParameter["schema"].to<JsonObject>()["type"] = "string";
    JsonObject effectStageItemPutStageIndexParameter = effectStageItemPutParameters.add<JsonObject>();
    effectStageItemPutStageIndexParameter["name"] = "stageIndex";
    effectStageItemPutStageIndexParameter["in"] = "path";
    effectStageItemPutStageIndexParameter["required"] = true;
    effectStageItemPutStageIndexParameter["schema"].to<JsonObject>()["type"] = "integer";

    JsonObject effectStageItemDelete = effectStageItemRoot["delete"].to<JsonObject>();
    effectStageItemDelete["operationId"] = "removeRenderingSegmentEffectStage";
    JsonArray effectStageItemDeleteParameters = effectStageItemDelete["parameters"].to<JsonArray>();
    JsonObject effectStageItemDeleteSegmentKeyParameter = effectStageItemDeleteParameters.add<JsonObject>();
    effectStageItemDeleteSegmentKeyParameter["name"] = "segmentKey";
    effectStageItemDeleteSegmentKeyParameter["in"] = "path";
    effectStageItemDeleteSegmentKeyParameter["required"] = true;
    effectStageItemDeleteSegmentKeyParameter["schema"].to<JsonObject>()["type"] = "string";
    JsonObject effectStageItemDeleteStageIndexParameter = effectStageItemDeleteParameters.add<JsonObject>();
    effectStageItemDeleteStageIndexParameter["name"] = "stageIndex";
    effectStageItemDeleteStageIndexParameter["in"] = "path";
    effectStageItemDeleteStageIndexParameter["required"] = true;
    effectStageItemDeleteStageIndexParameter["schema"].to<JsonObject>()["type"] = "integer";
    HttpOpenApiSupport::addJsonResponse(effectStageItemDelete, "200",
                                        "Rendering segment effect-stage item removal response.", "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(effectStageItemDelete, "400",
                                           "Invalid rendering segment effect-stage item removal request.");
    HttpOpenApiSupport::addProblemResponse(effectStageItemDelete, "404", "Rendering segment state not found.");
    HttpOpenApiSupport::addProblemResponse(effectStageItemDelete, "409",
                                           "Rendering segment effect-stage item removal conflict.");

    JsonDocument applyDraftDoc;
    JsonObject applyDraftRoot = applyDraftDoc.to<JsonObject>();
    JsonObject applyDraftPost = applyDraftRoot["post"].to<JsonObject>();
    applyDraftPost["operationId"] = "applyRenderingDraft";
    HttpOpenApiSupport::addJsonResponse(applyDraftPost, "200", "Rendering draft apply response.", "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(applyDraftPost, "409", "Rendering draft apply conflict.");

    JsonDocument discardDraftDoc;
    JsonObject discardDraftRoot = discardDraftDoc.to<JsonObject>();
    JsonObject discardDraftPost = discardDraftRoot["post"].to<JsonObject>();
    discardDraftPost["operationId"] = "discardRenderingDraft";
    HttpOpenApiSupport::addJsonResponse(discardDraftPost, "200", "Rendering draft discard response.",
                                        "MutationEnvelope");
    HttpOpenApiSupport::addProblemResponse(discardDraftPost, "409", "Rendering draft discard conflict.");

    const bool addOk = accessor->registerRoute("/api/rendering/outputs", addOutputDoc);
    const bool removeOk = accessor->registerRoute("/api/rendering/outputs/{outputKey}", removeOutputDoc);
    const bool addSegmentDefinitionOk =
        accessor->registerRoute("/api/rendering/segment-definitions", addSegmentDefinitionDoc);
    const bool removeSegmentDefinitionOk =
        accessor->registerRoute("/api/rendering/segment-definitions/{segmentKey}", removeSegmentDefinitionDoc);
    const bool upsertSegmentStateOk =
        accessor->registerRoute("/api/rendering/segment-states/{segmentKey}", upsertSegmentStateDoc);
    const bool removeSegmentStateOk =
        accessor->registerRoute("/api/rendering/segment-states/{segmentKey}", removeSegmentStateDoc);
    const bool renderModeOk =
        accessor->registerRoute("/api/rendering/segment-states/{segmentKey}/render-mode", renderModeDoc);
    const bool enabledOk = accessor->registerRoute("/api/rendering/segment-states/{segmentKey}/enabled", enabledDoc);
    const bool paletteOk = accessor->registerRoute("/api/rendering/segment-states/{segmentKey}/palette", paletteDoc);
    const bool displayOk = accessor->registerRoute("/api/rendering/segment-states/{segmentKey}/display", displayDoc);
    const bool effectStagesOk =
        accessor->registerRoute("/api/rendering/segment-states/{segmentKey}/effect-stages", effectStagesDoc);
    const bool effectStageItemOk = accessor->registerRoute(
        "/api/rendering/segment-states/{segmentKey}/effect-stages/{stageIndex}", effectStageItemDoc);
    const bool applyDraftOk = accessor->registerRoute("/api/rendering/draft/apply", applyDraftDoc);
    const bool discardDraftOk = accessor->registerRoute("/api/rendering/draft/discard", discardDraftDoc);
    return schemasOk && addOk && removeOk && addSegmentDefinitionOk && removeSegmentDefinitionOk &&
           upsertSegmentStateOk && removeSegmentStateOk && renderModeOk && enabledOk && paletteOk && displayOk &&
           effectStagesOk && effectStageItemOk && applyDraftOk && discardDraftOk;
}

} // namespace PicoLED