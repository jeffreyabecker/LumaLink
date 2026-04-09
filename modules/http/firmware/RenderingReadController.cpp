#include "modules/http/firmware/RenderingReadController.h"

#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/RenderingOpenApi.h"
#include "modules/http/firmware/RenderingSerialization.h"
#include "render/OutputJson.h"

#include <lumalink/http/routing/HandlerMatcher.h>

namespace lumalink::module::http
{

namespace
{

using ParameterizedUri = lumalink::http::routing::ParameterizedUri;
using GetWithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
using GetWithParams = lumalink::http::handlers::GetRequest::Invocation;

} // namespace

RenderingReadController::RenderingReadController(const RenderingReadService& service) : service_(service)
{
}

HandlerResult RenderingReadController::getOutputCapabilities(HttpRequestContext& context) const
{
    (void)context;
    return jsonResponse(lumalink::http::core::HttpStatus::Ok(),
                        rendering_serialization::makeOutputCapabilitiesDocument(service_.outputFactory()));
}

HandlerResult RenderingReadController::listOutputs(HttpRequestContext& context) const
{
    (void)context;
    const RenderingOutputsView outputsView = service_.listOutputs();

    JsonDocument response;
    JsonArray responseView = response.to<JsonArray>();
    for (const OutputDefinition& output : outputsView.outputs)
    {
        JsonDocument outputDocument = cloneOutputDocument(output);
        responseView.add(outputDocument.as<JsonVariantConst>());
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult RenderingReadController::getOutput(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const RenderingLookupResult<OutputDefinition> output = service_.findOutput(params.at("outputKey"));
    if (output.outcome != RenderingLookupOutcome::Ok || output.value == nullptr)
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Requested output definition was not found");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), cloneOutputDocument(*output.value));
}

lumalink::http::handlers::HandlerResult RenderingReadController::getSegmentDefinition(HttpRequestContext& context,
                                                                                      RouteParameters&& params) const
{
    (void)context;
    const RenderingLookupResult<SegmentDefinitionConfig> segment =
        service_.findSegmentDefinition(params.at("segmentKey"));
    if (segment.outcome != RenderingLookupOutcome::Ok || segment.value == nullptr)
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Requested segment definition was not found");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SegmentDefinitionSpec>(*segment.value, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Segment definition response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult RenderingReadController::getSegmentsOverview(HttpRequestContext& context) const
{
    (void)context;
    const RenderingSegmentDefinitionsView definitions = service_.listSegmentDefinitions();

    JsonDocument response;
    JsonArray responseView = response.to<JsonArray>();
    for (const SegmentDefinitionConfig& definition : definitions.definitions)
    {
        JsonObject item = responseView.add<JsonObject>();
        JsonDocument segmentDocument;
        const auto encoded = lumalink::json::serialize<SegmentDefinitionSpec>(definition, segmentDocument);
        if (!encoded.has_value())
        {
            return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                                   "Segments overview response could not be serialized");
        }

        item["segment"] = segmentDocument.as<JsonVariantConst>();
        item["active"] = definition.curated;
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

bool RenderingReadController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>("/api/rendering/output-capabilities",
                                                  GetWithoutParams{[this](HttpRequestContext& context) -> HandlerResult
                                                                   { return getOutputCapabilities(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/rendering/outputs",
            GetWithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return listOutputs(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/outputs/:outputKey"),
            GetWithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                          { return getOutput(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
            GetWithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                          { return getSegmentDefinition(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>("/api/rendering/segments/overview",
                                                  GetWithoutParams{[this](HttpRequestContext& context) -> HandlerResult
                                                                   { return getSegmentsOverview(context); }})
        .allowMethods("GET");

    return true;
}

bool RenderingReadController::registerOpenApi(openapi::OpenApiBuilder* accessor) const
{
    (void)accessor;
    return true;
}

} // namespace lumalink::module::http