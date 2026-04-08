#include "modules/http/firmware/HttpRenderingMutationController.h"

#include <optional>
#include <string>
#include <vector>

#include "modules/http/firmware/HttpCommonSerialization.h"
#include "modules/http/firmware/HttpOpenApiSupport.h"
#include "modules/http/firmware/HttpRenderingOpenApi.h"
#include "modules/http/firmware/HttpRenderingSerialization.h"
#include "render/RenderStateTypesJsonSpecs.h"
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

[[nodiscard]] bool hasValidNamedValue(const RenderEffectParameterDto& value)
{
    return !value.id.empty();
}

[[nodiscard]] bool validateSegmentDefinition(const SegmentDefinitionConfig& segment, std::string& error)
{
    if (segment.key.empty() || segment.title.empty())
    {
        error = "Fields 'segment.segmentKey' and 'segment.title' are required";
        return false;
    }

    for (const SegmentRunConfig& run : segment.runs)
    {
        if (run.outputKey.empty() || run.physicalLength == 0U)
        {
            error = "Each segment run requires 'outputKey' and 'pixelLength'";
            return false;
        }
    }

    return true;
}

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
            return mutationResponse("created");
        case HttpRenderingMutationOutcome::Updated:
            return mutationResponse("updated");
        case HttpRenderingMutationOutcome::Deleted:
            return mutationResponse("deleted");
        case HttpRenderingMutationOutcome::Applied:
            return mutationResponse("applied");
        case HttpRenderingMutationOutcome::Discarded:
            return mutationResponse("discarded");
        case HttpRenderingMutationOutcome::NoChange:
            return mutationResponse("noChange");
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
    const JsonObjectConst outputJson = body.as<JsonObjectConst>();
    if (outputJson.isNull())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Output definition body must be a valid object");
    }

    return serviceMutationResponse(service_.upsertOutput(OutputDefinition(std::move(body))),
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
    const auto request =
        deserializeBody<SegmentDefinitionConfig, http_rendering_json::SegmentDefinitionSpec>(body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Segment definition body must be valid");
    }

    std::string error;
    if (!validateSegmentDefinition(*request, error))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    return serviceMutationResponse(service_.upsertSegmentDefinition(*request),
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
    const auto request = deserializeBody<http_rendering_json::SegmentRenderModeRequest,
                                         http_rendering_json::SegmentRenderModeRequestSpec>(
        body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Request body must be a valid SegmentRenderModeRequest payload");
    }

    SegmentRenderMode renderMode;
    const std::string_view renderModeValue = request->renderMode;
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
    const auto request = deserializeBody<http_rendering_json::SegmentEnabledRequest,
                                         http_rendering_json::SegmentEnabledRequestSpec>(
        body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Request body must be a valid SegmentEnabledRequest payload");
    }

    const HttpRenderingMutationResult result = service_.updateSegmentEnabled(segmentKey, request->enabled);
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
    const auto request = deserializeBody<http_rendering_json::SegmentPaletteRequest,
                                         http_rendering_json::SegmentPaletteRequestSpec>(
        body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Request body must be a valid SegmentPaletteRequest payload");
    }

    if (request->paletteSource.empty())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'paletteSource' is required");
    }

    for (const RenderPaletteParameterDto& parameter : request->paletteParameters)
    {
        if (!hasValidNamedValue(parameter))
        {
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                                   "Palette parameters must contain 'id' and 'value'");
        }
    }

    const HttpRenderingMutationResult result =
        service_.updateSegmentPalette(segmentKey, request->paletteSource, std::move(request->paletteParameters));
    if (result.outcome == HttpRenderingMutationOutcome::NotFound)
    {
        return missingSegmentStateResponse("Segment state must exist before its palette can be changed");
    }

    return serviceMutationResponse(result, "Segment state must exist before its palette can be changed",
                                   "Palette update was rejected by the rendering manager");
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

bool HttpRenderingMutationController::registerOpenApi(http::openapi::OpenApiBuilder* accessor) const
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
    http_openapi_support::addJsonRequestBody(addOutputPost, "OutputDefinition");
    http_openapi_support::addJsonResponse(addOutputPost, "200", "Rendering output mutation response.",
                                          "MutationOutcome");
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
                                          "MutationOutcome");
    http_openapi_support::addProblemResponse(removeOutputDelete, "404", "Rendering output not found.");
    http_openapi_support::addProblemResponse(removeOutputDelete, "409", "Rendering output removal conflict.");

    JsonDocument addSegmentDefinitionDoc;
    JsonObject addSegmentDefinitionRoot = addSegmentDefinitionDoc.to<JsonObject>();
    JsonObject addSegmentDefinitionPost = addSegmentDefinitionRoot["post"].to<JsonObject>();
    addSegmentDefinitionPost["operationId"] = "addRenderingSegmentDefinition";
    http_openapi_support::addJsonRequestBody(addSegmentDefinitionPost, "SegmentDefinition");
    http_openapi_support::addJsonResponse(addSegmentDefinitionPost, "200",
                                          "Rendering segment definition mutation response.", "MutationOutcome");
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
                                          "Rendering segment definition removal response.", "MutationOutcome");
    http_openapi_support::addProblemResponse(removeSegmentDefinitionDelete, "404",
                                             "Rendering segment definition not found.");
    http_openapi_support::addProblemResponse(removeSegmentDefinitionDelete, "409",
                                             "Rendering segment definition removal conflict.");

    JsonDocument upsertSegmentStateDoc;
    JsonObject upsertSegmentStateRoot = upsertSegmentStateDoc.to<JsonObject>();
    JsonObject upsertSegmentStatePut = upsertSegmentStateRoot["put"].to<JsonObject>();
    upsertSegmentStatePut["operationId"] = "upsertRenderingSegmentState";
    http_openapi_support::addJsonResponse(upsertSegmentStatePut, "200", "Rendering segment state mutation response.",
                                          "MutationOutcome");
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
                                          "MutationOutcome");
    http_openapi_support::addProblemResponse(removeSegmentStateDelete, "404", "Rendering segment state not found.");
    http_openapi_support::addProblemResponse(removeSegmentStateDelete, "409",
                                             "Rendering segment state removal conflict.");

    JsonDocument enabledDoc;
    JsonObject enabledRoot = enabledDoc.to<JsonObject>();
    JsonObject enabledPut = enabledRoot["put"].to<JsonObject>();
    enabledPut["operationId"] = "setRenderingSegmentEnabled";
    http_openapi_support::addJsonRequestBody(enabledPut, "SegmentEnabledRequest");
    http_openapi_support::addJsonResponse(enabledPut, "200", "Rendering segment enabled mutation response.",
                                          "MutationOutcome");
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