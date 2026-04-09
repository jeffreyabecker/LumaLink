#include "modules/http/firmware/RenderingMutationController.h"

#include <string>

#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/RenderingOpenApi.h"
#include "modules/http/firmware/RenderingReadController.h"
#include "modules/http/firmware/RenderingSerialization.h"
#include "render/OutputJson.h"

#include <lumalink/http/routing/HandlerMatcher.h>

namespace lumalink::module::http
{

namespace
{

using ParameterizedUri = lumalink::http::routing::ParameterizedUri;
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

[[nodiscard]] HandlerResult serviceMutationResponse(const RenderingMutationResult& result,
                                                    std::string_view notFoundMessage, std::string_view conflictMessage)
{
    switch (result.outcome)
    {
        case RenderingMutationOutcome::Created:
            return mutationResponse("created");
        case RenderingMutationOutcome::Updated:
            return mutationResponse("updated");
        case RenderingMutationOutcome::Deleted:
            return mutationResponse("deleted");
        case RenderingMutationOutcome::InvalidRequest:
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                                   std::string(conflictMessage));
        case RenderingMutationOutcome::NotFound:
            return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                                   std::string(notFoundMessage));
        case RenderingMutationOutcome::Conflict:
            return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                                   std::string(conflictMessage));
    }

    return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict", std::string(conflictMessage));
}

} // namespace

RenderingMutationController::RenderingMutationController(const RenderingMutationService& service) : service_(service)
{
}

HandlerResult RenderingMutationController::deleteOutput(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    return serviceMutationResponse(service_.deleteOutput(params.at("outputKey")),
                                   "Requested output definition was not found",
                                   "Output definition could not be removed by the rendering manager");
}

HandlerResult RenderingMutationController::upsertOutput(HttpRequestContext& context, JsonDocument&& body) const
{
    (void)context;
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
RenderingMutationController::deleteSegmentDefinition(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    return serviceMutationResponse(service_.deleteSegmentDefinition(params.at("segmentKey")),
                                   "Requested segment definition was not found",
                                   "Segment definition could not be removed by the rendering manager");
}

HandlerResult RenderingMutationController::upsertSegmentDefinition(HttpRequestContext& context,
                                                                   JsonDocument&& body) const
{
    (void)context;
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

bool RenderingMutationController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/outputs/:outputKey"),
            GetWithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                          { return deleteOutput(context, std::move(params)); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/rendering/outputs",
            JsonWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return upsertOutput(context, std::move(body)); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
            GetWithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                          { return deleteSegmentDefinition(context, std::move(params)); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/rendering/segment-definitions",
            JsonWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return upsertSegmentDefinition(context, std::move(body)); }})
        .allowMethods("POST");

    return true;
}

bool RenderingMutationController::registerOpenApi(openapi::OpenApiBuilder* accessor) const
{
    (void)accessor;
    return true;
}

} // namespace lumalink::module::http