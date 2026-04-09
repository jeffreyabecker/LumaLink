#include "modules/http/firmware/HttpRenderingMutationController.h"

#include <string>

#include "modules/http/firmware/HttpCommon.h"
#include "modules/http/firmware/HttpRenderingOpenApi.h"
#include "modules/http/firmware/HttpRenderingReadController.h"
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
using GetWithParams = lumalink::http::handlers::GetRequest::Invocation;
using JsonWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;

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
        lumalink::json::deserialize<SegmentDefinitionConfig, SegmentDefinitionSpec>(body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return parserErrorResponse(request.error());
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

    return true;
}

bool HttpRenderingMutationController::registerOpenApi(http::openapi::ModuleOpenApiBuilder* accessor) const
{
    (void)accessor;
    return true;
}

} // namespace lumalink