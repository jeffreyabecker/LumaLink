#include "modules/http/firmware/HttpRenderingReadController.h"

#include "modules/http/firmware/HttpCommon.h"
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

} // namespace

HttpRenderingReadController::HttpRenderingReadController(const HttpRenderingReadService& service) : service_(service)
{
}

lumalink::http::handlers::HandlerResult HttpRenderingReadController::getOutputCapabilities() const
{
    return jsonResponse(lumalink::http::core::HttpStatus::Ok(),
                        http_rendering_serialization::makeOutputCapabilitiesDocument(service_.outputFactory()));
}

lumalink::http::handlers::HandlerResult HttpRenderingReadController::listOutputs() const
{
    const HttpRenderingOutputsView outputsView = service_.listOutputs();

    JsonDocument response;
    JsonArray responseView = response.to<JsonArray>();
    for (const OutputDefinition& output : outputsView.outputs)
    {
        JsonDocument outputDocument = cloneOutputDocument(output);
        responseView.add(outputDocument.as<JsonVariantConst>());
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpRenderingReadController::getOutput(std::string_view outputKey) const
{
    const HttpRenderingLookupResult<OutputDefinition> output = service_.findOutput(outputKey);
    if (output.outcome != HttpRenderingLookupOutcome::Ok || output.value == nullptr)
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Requested output definition was not found");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), cloneOutputDocument(*output.value));
}

lumalink::http::handlers::HandlerResult
HttpRenderingReadController::getSegmentDefinition(std::string_view segmentKey) const
{
    const HttpRenderingLookupResult<SegmentDefinitionConfig> segment = service_.findSegmentDefinition(segmentKey);
    if (segment.outcome != HttpRenderingLookupOutcome::Ok || segment.value == nullptr)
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

lumalink::http::handlers::HandlerResult HttpRenderingReadController::getSegmentsOverview() const
{
    const HttpRenderingSegmentDefinitionsView definitions = service_.listSegmentDefinitions();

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

bool HttpRenderingReadController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/rendering/output-capabilities",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->getOutputCapabilities(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/rendering/outputs",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->listOutputs(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/outputs/:outputKey"),
            GetWithParams{
                [this](HttpRequestContext&, RouteParameters&& params) -> lumalink::http::handlers::HandlerResult
                { return this->getOutput(params.at("outputKey")); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
            GetWithParams{
                [this](HttpRequestContext&, RouteParameters&& params) -> lumalink::http::handlers::HandlerResult
                { return this->getSegmentDefinition(params.at("segmentKey")); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/rendering/segments/overview",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->getSegmentsOverview(); }})
        .allowMethods("GET");

    return true;
}

bool HttpRenderingReadController::registerOpenApi(http::openapi::ModuleOpenApiBuilder* accessor) const
{
    (void)accessor;
    return true;
}

} // namespace lumalink