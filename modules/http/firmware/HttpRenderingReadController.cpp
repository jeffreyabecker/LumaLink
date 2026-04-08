#include "modules/http/firmware/HttpRenderingReadController.h"

#include "modules/http/firmware/HttpCommonSerialization.h"
#include "modules/http/firmware/HttpOpenApiSupport.h"
#include "modules/http/firmware/HttpRenderingOpenApi.h"
#include "modules/http/firmware/HttpRenderingSerialization.h"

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

using namespace http_common_serialization;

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

    http_rendering_json::OutputsResponse responseView;
    responseView.schemaVersion = HttpApiSchemaVersion;
    responseView.stateVersion = outputsView.stateVersion;
    responseView.outputs.reserve(outputsView.outputs.size());

    std::vector<JsonDocument> configDocuments;
    configDocuments.reserve(outputsView.outputs.size());
    for (const OutputDefinition& output : outputsView.outputs)
    {
        configDocuments.emplace_back();
        responseView.outputs.push_back(
            http_rendering_serialization::makeOutputDefinitionView(output, configDocuments.back()));
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_rendering_json::OutputsResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Outputs response could not be serialized");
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

    JsonDocument configDocument;
    const http_rendering_json::OutputResponse responseView{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = output.stateVersion,
        .output = http_rendering_serialization::makeOutputDefinitionView(*output.value, configDocument),
    };

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_rendering_json::OutputResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Output response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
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

    const http_rendering_json::SegmentDefinitionResponse responseView{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = segment.stateVersion,
        .segment = *segment.value,
    };

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_rendering_json::SegmentDefinitionResponseSpec>(responseView, response);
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

    http_rendering_json::SegmentsOverviewResponse responseView;
    responseView.schemaVersion = HttpApiSchemaVersion;
    responseView.stateVersion = definitions.stateVersion;
    responseView.segments.reserve(definitions.definitions.size());
    for (const SegmentDefinitionConfig& definition : definitions.definitions)
    {
        http_rendering_json::SegmentsOverviewItem item;
        item.segment = definition;
        item.active = definition.curated;

        responseView.segments.push_back(std::move(item));
    }

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_rendering_json::SegmentsOverviewResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Segments overview response could not be serialized");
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

bool HttpRenderingReadController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    const bool schemasOk =
        http_openapi_support::registerCommonSchemas(*accessor) && registerRenderingOpenApiSchemas(*accessor);

    JsonDocument capabilitiesDoc;
    JsonObject capabilitiesRoot = capabilitiesDoc.to<JsonObject>();
    JsonObject capabilitiesGet = capabilitiesRoot["get"].to<JsonObject>();
    capabilitiesGet["operationId"] = "getRenderingOutputCapabilities";
    http_openapi_support::addJsonResponse(capabilitiesGet, "200", "Output capability catalog.",
                                          "OutputCapabilitiesResponse");

    JsonDocument outputsDoc;
    JsonObject outputsRoot = outputsDoc.to<JsonObject>();
    JsonObject outputsGet = outputsRoot["get"].to<JsonObject>();
    outputsGet["operationId"] = "getRenderingOutputs";
    http_openapi_support::addJsonResponse(outputsGet, "200", "Rendering outputs response.", "OutputsResponse");

    JsonDocument outputItemDoc;
    JsonObject outputItemRoot = outputItemDoc.to<JsonObject>();
    JsonObject outputItemGet = outputItemRoot["get"].to<JsonObject>();
    outputItemGet["operationId"] = "getRenderingOutput";
    JsonArray outputItemParameters = outputItemGet["parameters"].to<JsonArray>();
    JsonObject outputKeyParameter = outputItemParameters.add<JsonObject>();
    outputKeyParameter["name"] = "outputKey";
    outputKeyParameter["in"] = "path";
    outputKeyParameter["required"] = true;
    outputKeyParameter["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(outputItemGet, "200", "Rendering output response.", "OutputResponse");
    http_openapi_support::addProblemResponse(outputItemGet, "404", "Rendering output not found.");

    JsonDocument segmentDefinitionsItemDoc;
    JsonObject segmentDefinitionsItemRoot = segmentDefinitionsItemDoc.to<JsonObject>();
    JsonObject segmentDefinitionsItemGet = segmentDefinitionsItemRoot["get"].to<JsonObject>();
    segmentDefinitionsItemGet["operationId"] = "getRenderingSegmentDefinition";
    JsonArray segmentDefinitionParameters = segmentDefinitionsItemGet["parameters"].to<JsonArray>();
    JsonObject segmentDefinitionKeyParameter = segmentDefinitionParameters.add<JsonObject>();
    segmentDefinitionKeyParameter["name"] = "segmentKey";
    segmentDefinitionKeyParameter["in"] = "path";
    segmentDefinitionKeyParameter["required"] = true;
    segmentDefinitionKeyParameter["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(segmentDefinitionsItemGet, "200", "Rendering segment definition response.",
                                          "SegmentDefinitionResponse");
    http_openapi_support::addProblemResponse(segmentDefinitionsItemGet, "404",
                                             "Rendering segment definition not found.");

    JsonDocument segmentsOverviewDoc;
    JsonObject segmentsOverviewRoot = segmentsOverviewDoc.to<JsonObject>();
    JsonObject segmentsOverviewGet = segmentsOverviewRoot["get"].to<JsonObject>();
    segmentsOverviewGet["operationId"] = "getRenderingSegmentsOverview";
    http_openapi_support::addJsonResponse(segmentsOverviewGet, "200", "Rendering segments overview response.",
                                          "SegmentsOverviewResponse");

    const bool capabilitiesOk = accessor->registerRoute("/api/rendering/output-capabilities", capabilitiesDoc);
    const bool outputsOk = accessor->registerRoute("/api/rendering/outputs", outputsDoc);
    const bool outputItemOk = accessor->registerRoute("/api/rendering/outputs/{outputKey}", outputItemDoc);
    const bool segmentDefinitionsItemOk =
        accessor->registerRoute("/api/rendering/segment-definitions/{segmentKey}", segmentDefinitionsItemDoc);
    const bool segmentsOverviewOk = accessor->registerRoute("/api/rendering/segments/overview", segmentsOverviewDoc);
    return schemasOk && capabilitiesOk && outputsOk && outputItemOk && segmentDefinitionsItemOk && segmentsOverviewOk;
}

} // namespace lumalink