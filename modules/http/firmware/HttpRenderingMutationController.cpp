#include "modules/http/firmware/HttpRenderingMutationController.h"

#include <optional>
#include <string>
#include <vector>

#include "modules/http/firmware/HttpOpenApiSupport.h"
#include "modules/http/firmware/HttpRenderingOpenApi.h"
#include "modules/http/firmware/HttpRenderingSerialization.h"
#include "render/OutputJson.h"

#include <lumalink/http/routing/HandlerMatcher.h>

namespace lumalink
{

namespace
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using ParameterizedUri = lumalink::http::routing::ParameterizedUri;
using RouteParameters = lumalink::http::handlers::RouteParameters;
using GetWithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
using GetWithParams = lumalink::http::handlers::GetRequest::Invocation;
using JsonWithParams = lumalink::http::handlers::Json::Invocation;
using JsonWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;

using namespace http_rendering_serialization;

[[nodiscard]] lumalink::http::handlers::HandlerResult missingSegmentStateResponse(std::string_view message)
{
    return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found", std::string(message));
}

[[nodiscard]] lumalink::http::handlers::HandlerResult serviceMutationResponse(const HttpRenderingMutationResult& result,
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
        case HttpRenderingMutationOutcome::InvalidRequest:
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                                   std::string(conflictMessage));
        case HttpRenderingMutationOutcome::NotFound:
            return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                                   std::string(notFoundMessage));
        case HttpRenderingMutationOutcome::Conflict:
            return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                                   std::string(conflictMessage));
    }

    return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict", std::string(conflictMessage));
}

} // namespace

HttpRenderingMutationController::HttpRenderingMutationController(const HttpRenderingMutationService& service)
    : service_(service)
{
}

lumalink::http::handlers::HandlerResult HttpRenderingMutationController::deleteOutput(std::string_view outputKey) const
{
    return serviceMutationResponse(service_.deleteOutput(outputKey), "Requested output definition was not found",
                                   "Output definition could not be removed by the rendering manager");
}

lumalink::http::handlers::HandlerResult HttpRenderingMutationController::upsertOutput(JsonDocument&& body) const
{
    OutputDefinition output;
    std::string error;
    if (!parseOutputDefinitionRequest(body, output, error))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    return serviceMutationResponse(service_.upsertOutput(std::move(output)),
                                   "Requested output definition was not found",
                                   "Output definition was rejected by the rendering manager");
}

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::deleteSegmentDefinition(std::string_view segmentKey) const
{
    return serviceMutationResponse(service_.deleteSegmentDefinition(segmentKey),
                                   "Requested segment definition was not found",
                                   "Segment definition could not be removed by the rendering manager");
}

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::upsertSegmentDefinition(JsonDocument&& body) const
{
    SegmentDefinitionConfig segment;
    std::string error;
    if (!parseSegmentDefinitionRequest(body, segment, error))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    return serviceMutationResponse(service_.upsertSegmentDefinition(std::move(segment)),
                                   "Requested segment definition was not found",
                                   "Segment definition must reference existing outputs, stay within output bounds, "
                                   "avoid overlapping runs, and stay outside the staged render-draft workflow");
}

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::upsertSegmentState(std::string_view segmentKey) const
{
    return serviceMutationResponse(service_.upsertSegmentState(segmentKey),
                                   "Requested segment key is not defined in the current rendering topology",
                                   "Segment-state upsert was rejected by the rendering manager");
}

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::deleteSegmentState(std::string_view segmentKey) const
{
    return serviceMutationResponse(service_.deleteSegmentState(segmentKey),
                                   "Requested segment key is not defined in the current rendering topology",
                                   "Segment-state removal was rejected by the rendering manager");
}

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::updateSegmentRenderMode(std::string_view segmentKey, JsonDocument&& body) const
{
    SegmentRenderMode renderMode;
    const std::string_view renderModeValue = body["renderMode"] | "";
    if (!tryParseSegmentRenderMode(renderModeValue, renderMode))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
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

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::updateSegmentEnabled(std::string_view segmentKey, JsonDocument&& body) const
{
    if (body["enabled"].isNull())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'enabled' is required");
    }

    const HttpRenderingMutationResult result = service_.updateSegmentEnabled(segmentKey, body["enabled"] | false);
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Requested segment key is not defined in the current rendering topology");
    }

    return serviceMutationResponse(result, "Requested segment key is not defined in the current rendering topology",
                                   "Enabled-state update was rejected by the rendering manager");
}

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::updateSegmentPalette(std::string_view segmentKey, JsonDocument&& body) const
{
    const std::string paletteSource = body["paletteSource"] | "";
    if (paletteSource.empty())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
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
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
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

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::updateSegmentDisplay(std::string_view segmentKey, JsonDocument&& body) const
{
    std::vector<lw::Color> colors;
    std::string error;
    if (!parseDisplayColorsRequest(body, colors, error))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    const HttpRenderingMutationResult result = service_.updateSegmentDisplay(segmentKey, std::move(colors));
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Segment state must exist before direct display can be written");
    }

    return serviceMutationResponse(result, "Segment state must exist before direct display can be written",
                                   "Direct display update was rejected by the rendering manager");
}

lumalink::http::handlers::HandlerResult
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
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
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

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::deleteSegmentEffectStage(std::string_view segmentKey,
                                                          std::string_view stageIndexValue) const
{
    const std::optional<uint32_t> stageIndex = parseUint32(stageIndexValue);
    if (!stageIndex.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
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

lumalink::http::handlers::HandlerResult
HttpRenderingMutationController::updateSegmentEffectStage(std::string_view segmentKey, std::string_view stageIndexValue,
                                                          JsonDocument&& body) const
{
    const std::optional<uint32_t> stageIndex = parseUint32(stageIndexValue);
    if (!stageIndex.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Route parameter 'stageIndex' must be an unsigned integer");
    }

    ConfiguredRenderEffectStage effectStage;
    if (!parseEffectStage(body["effectStage"].as<JsonObjectConst>(), effectStage))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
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

lumalink::http::handlers::HandlerResult HttpRenderingMutationController::applyDraft() const
{
    return serviceMutationResponse(service_.applyDraft(), "Rendering draft could not be applied",
                                   "Rendering draft could not be applied");
}

lumalink::http::handlers::HandlerResult HttpRenderingMutationController::discardDraft() const
{
    return serviceMutationResponse(service_.discardDraft(), "Rendering draft could not be discarded",
                                   "Rendering draft could not be discarded");
}

bool HttpRenderingMutationController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/outputs/:outputKey"),
            GetWithParams{
                [this](HttpRequestContext&, RouteParameters&& params) -> lumalink::http::handlers::HandlerResult
                { return this->deleteOutput(params.at("outputKey")); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/rendering/outputs",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->upsertOutput(std::move(body)); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
            GetWithParams{
                [this](HttpRequestContext&, RouteParameters&& params) -> lumalink::http::handlers::HandlerResult
                { return this->deleteSegmentDefinition(params.at("segmentKey")); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/rendering/segment-definitions",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->upsertSegmentDefinition(std::move(body)); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey"),
            GetWithParams{
                [this](HttpRequestContext&, RouteParameters&& params) -> lumalink::http::handlers::HandlerResult
                { return this->upsertSegmentState(params.at("segmentKey")); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey"),
            GetWithParams{
                [this](HttpRequestContext&, RouteParameters&& params) -> lumalink::http::handlers::HandlerResult
                { return this->deleteSegmentState(params.at("segmentKey")); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/internal/rendering/segment-states/:segmentKey/render-mode"),
            JsonWithParams{[this](HttpRequestContext&, RouteParameters&& params,
                                  JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                           { return this->updateSegmentRenderMode(params.at("segmentKey"), std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/enabled"),
            JsonWithParams{[this](HttpRequestContext&, RouteParameters&& params,
                                  JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                           { return this->updateSegmentEnabled(params.at("segmentKey"), std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/internal/rendering/segment-states/:segmentKey/palette"),
            JsonWithParams{[this](HttpRequestContext&, RouteParameters&& params,
                                  JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                           { return this->updateSegmentPalette(params.at("segmentKey"), std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/internal/rendering/segment-states/:segmentKey/display"),
            JsonWithParams{[this](HttpRequestContext&, RouteParameters&& params,
                                  JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                           { return this->updateSegmentDisplay(params.at("segmentKey"), std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/internal/rendering/segment-states/:segmentKey/effect-stages"),
            JsonWithParams{[this](HttpRequestContext&, RouteParameters&& params,
                                  JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                           { return this->replaceSegmentEffectStages(params.at("segmentKey"), std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/internal/rendering/segment-states/:segmentKey/effect-stages/:stageIndex"),
            GetWithParams{
                [this](HttpRequestContext&, RouteParameters&& params) -> lumalink::http::handlers::HandlerResult
                { return this->deleteSegmentEffectStage(params.at("segmentKey"), params.at("stageIndex")); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            ParameterizedUri("/api/internal/rendering/segment-states/:segmentKey/effect-stages/:stageIndex"),
            JsonWithParams{[this](HttpRequestContext&, RouteParameters&& params,
                                  JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                           {
                               return this->updateSegmentEffectStage(params.at("segmentKey"), params.at("stageIndex"),
                                                                     std::move(body));
                           }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/internal/rendering/draft/apply",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->applyDraft(); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/internal/rendering/draft/discard",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->discardDraft(); }})
        .allowMethods("POST");

    return true;
}

bool HttpRenderingMutationController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    const bool schemasOk =
        http_openapi_support::registerCommonSchemas(*accessor) && registerRenderingOpenApiSchemas(*accessor);

    JsonDocument addOutputDoc;
    JsonObject addOutputRoot = addOutputDoc.to<JsonObject>();
    JsonObject addOutputPost = addOutputRoot["post"].to<JsonObject>();
    addOutputPost["operationId"] = "addRenderingOutput";
    http_openapi_support::addJsonRequestBody(addOutputPost, "OutputDefinitionRequest");
    http_openapi_support::addJsonResponse(addOutputPost, "200", "Rendering output mutation response.",
                                          "MutationEnvelope");
    http_openapi_support::addProblemResponse(addOutputPost, "400", "Invalid rendering output request.");
    http_openapi_support::addProblemResponse(addOutputPost, "409", "Rendering output mutation conflict.");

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
    http_openapi_support::addJsonResponse(removeOutputDelete, "200", "Rendering output removal response.",
                                          "MutationEnvelope");
    http_openapi_support::addProblemResponse(removeOutputDelete, "404", "Rendering output not found.");
    http_openapi_support::addProblemResponse(removeOutputDelete, "409", "Rendering output removal conflict.");

    JsonDocument addSegmentDefinitionDoc;
    JsonObject addSegmentDefinitionRoot = addSegmentDefinitionDoc.to<JsonObject>();
    JsonObject addSegmentDefinitionPost = addSegmentDefinitionRoot["post"].to<JsonObject>();
    addSegmentDefinitionPost["operationId"] = "addRenderingSegmentDefinition";
    http_openapi_support::addJsonRequestBody(addSegmentDefinitionPost, "SegmentDefinitionRequest");
    http_openapi_support::addJsonResponse(addSegmentDefinitionPost, "200",
                                          "Rendering segment definition mutation response.", "MutationEnvelope");
    http_openapi_support::addProblemResponse(addSegmentDefinitionPost, "400",
                                             "Invalid rendering segment definition request.");
    http_openapi_support::addProblemResponse(addSegmentDefinitionPost, "409", "Rendering segment definition conflict.");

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
    http_openapi_support::addJsonResponse(removeSegmentDefinitionDelete, "200",
                                          "Rendering segment definition removal response.", "MutationEnvelope");
    http_openapi_support::addProblemResponse(removeSegmentDefinitionDelete, "404",
                                             "Rendering segment definition not found.");
    http_openapi_support::addProblemResponse(removeSegmentDefinitionDelete, "409",
                                             "Rendering segment definition removal conflict.");

    JsonDocument upsertSegmentStateDoc;
    JsonObject upsertSegmentStateRoot = upsertSegmentStateDoc.to<JsonObject>();
    JsonObject upsertSegmentStatePut = upsertSegmentStateRoot["put"].to<JsonObject>();
    upsertSegmentStatePut["operationId"] = "upsertRenderingSegmentState";
    http_openapi_support::addJsonResponse(upsertSegmentStatePut, "200", "Rendering segment state mutation response.",
                                          "MutationEnvelope");
    http_openapi_support::addProblemResponse(upsertSegmentStatePut, "404", "Rendering segment state key not found.");
    http_openapi_support::addProblemResponse(upsertSegmentStatePut, "409", "Rendering segment state conflict.");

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
    http_openapi_support::addJsonResponse(removeSegmentStateDelete, "200", "Rendering segment state removal response.",
                                          "MutationEnvelope");
    http_openapi_support::addProblemResponse(removeSegmentStateDelete, "404", "Rendering segment state not found.");
    http_openapi_support::addProblemResponse(removeSegmentStateDelete, "409",
                                             "Rendering segment state removal conflict.");

    JsonDocument enabledDoc;
    JsonObject enabledRoot = enabledDoc.to<JsonObject>();
    JsonObject enabledPut = enabledRoot["put"].to<JsonObject>();
    enabledPut["operationId"] = "setRenderingSegmentEnabled";
    http_openapi_support::addJsonRequestBody(enabledPut, "SegmentEnabledRequest");
    http_openapi_support::addJsonResponse(enabledPut, "200", "Rendering segment enabled mutation response.",
                                          "MutationEnvelope");
    http_openapi_support::addProblemResponse(enabledPut, "400", "Invalid rendering segment enabled request.");
    http_openapi_support::addProblemResponse(enabledPut, "404", "Rendering segment key not found.");
    http_openapi_support::addProblemResponse(enabledPut, "409", "Rendering segment enabled conflict.");
    JsonArray enabledParameters = enabledPut["parameters"].to<JsonArray>();
    JsonObject enabledSegmentKeyParameter = enabledParameters.add<JsonObject>();
    enabledSegmentKeyParameter["name"] = "segmentKey";
    enabledSegmentKeyParameter["in"] = "path";
    enabledSegmentKeyParameter["required"] = true;
    enabledSegmentKeyParameter["schema"].to<JsonObject>()["type"] = "string";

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
    const bool enabledOk = accessor->registerRoute("/api/rendering/segment-states/{segmentKey}/enabled", enabledDoc);
    return schemasOk && addOk && removeOk && addSegmentDefinitionOk && removeSegmentDefinitionOk &&
           upsertSegmentStateOk && removeSegmentStateOk && enabledOk;
}

} // namespace lumalink