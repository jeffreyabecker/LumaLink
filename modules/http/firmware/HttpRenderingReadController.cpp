#include "modules/http/firmware/HttpRenderingReadController.h"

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

using namespace http_rendering_serialization;

} // namespace

HttpRenderingReadController::HttpRenderingReadController(const HttpRenderingReadService& service) : service_(service)
{
}

lumalink::http::handlers::HandlerResult HttpRenderingReadController::getOutputCapabilities() const
{
    return jsonResponse(lumalink::http::core::HttpStatus::Ok(),
                        makeOutputCapabilitiesDocument(service_.outputFactory()));
}

lumalink::http::handlers::HandlerResult HttpRenderingReadController::listOutputs() const
{
    const HttpRenderingOutputsView outputsView = service_.listOutputs();

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = outputsView.stateVersion;

    JsonArray outputs = root["outputs"].to<JsonArray>();
    for (const OutputDefinition& output : outputsView.outputs)
    {
        JsonObject outputJson = outputs.add<JsonObject>();
        writeOutputDefinition(outputJson, output);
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

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = output.stateVersion;
    JsonObject outputJson = root["output"].to<JsonObject>();
    writeOutputDefinition(outputJson, *output.value);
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

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = segment.stateVersion;
    JsonObject segmentJson = root["segment"].to<JsonObject>();
    writeSegmentDefinition(segmentJson, *segment.value);
    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpRenderingReadController::listSegmentStates() const
{
    const HttpRenderingSegmentStatesView segmentStates = service_.listSegmentStates();

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = segmentStates.stateVersion;

    JsonArray segments = root["segments"].to<JsonArray>();
    for (const ConfiguredRenderSegmentState& segment : segmentStates.segments)
    {
        JsonObject segmentJson = segments.add<JsonObject>();
        writeSegmentState(segmentJson, segment);
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpRenderingReadController::getSegmentsOverview() const
{
    const HttpRenderingSegmentDefinitionsView definitions = service_.listSegmentDefinitions();

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = definitions.stateVersion;

    JsonArray segments = root["segments"].to<JsonArray>();
    for (const SegmentDefinitionConfig& definition : definitions.definitions)
    {
        JsonObject item = segments.add<JsonObject>();
        JsonObject segmentJson = item["segment"].to<JsonObject>();
        writeSegmentDefinition(segmentJson, definition);

        const HttpRenderingLookupResult<ConfiguredRenderSegmentState> activeState =
            service_.findSegmentState(definition.key);
        item["active"] = definition.curated;
        if (activeState.value != nullptr)
        {
            JsonObject activeStateJson = item["activeState"].to<JsonObject>();
            writeSegmentState(activeStateJson, *activeState.value);
        }
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpRenderingReadController::getSegmentState(std::string_view segmentKey) const
{
    const HttpRenderingLookupResult<ConfiguredRenderSegmentState> segment = service_.findSegmentState(segmentKey);
    if (segment.outcome != HttpRenderingLookupOutcome::Ok || segment.value == nullptr)
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Requested segment state was not found");
    }

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = segment.stateVersion;
    JsonObject segmentJson = root["segment"].to<JsonObject>();
    writeSegmentState(segmentJson, *segment.value);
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
            "/api/rendering/segment-states",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->listSegmentStates(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/rendering/segments/overview",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->getSegmentsOverview(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey"),
            GetWithParams{
                [this](HttpRequestContext&, RouteParameters&& params) -> lumalink::http::handlers::HandlerResult
                { return this->getSegmentState(params.at("segmentKey")); }})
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

    JsonDocument segmentStatesDoc;
    JsonObject segmentStatesRoot = segmentStatesDoc.to<JsonObject>();
    JsonObject segmentStatesGet = segmentStatesRoot["get"].to<JsonObject>();
    segmentStatesGet["operationId"] = "getRenderingSegmentStates";
    http_openapi_support::addJsonResponse(segmentStatesGet, "200", "Rendering segment states response.",
                                          "SegmentStatesResponse");

    JsonDocument segmentsOverviewDoc;
    JsonObject segmentsOverviewRoot = segmentsOverviewDoc.to<JsonObject>();
    JsonObject segmentsOverviewGet = segmentsOverviewRoot["get"].to<JsonObject>();
    segmentsOverviewGet["operationId"] = "getRenderingSegmentsOverview";
    http_openapi_support::addJsonResponse(segmentsOverviewGet, "200", "Rendering segments overview response.",
                                          "SegmentsOverviewResponse");

    JsonDocument segmentStateItemDoc;
    JsonObject segmentStateItemRoot = segmentStateItemDoc.to<JsonObject>();
    JsonObject segmentStateItemGet = segmentStateItemRoot["get"].to<JsonObject>();
    segmentStateItemGet["operationId"] = "getRenderingSegmentState";
    JsonArray segmentStateParameters = segmentStateItemGet["parameters"].to<JsonArray>();
    JsonObject segmentStateKeyParameter = segmentStateParameters.add<JsonObject>();
    segmentStateKeyParameter["name"] = "segmentKey";
    segmentStateKeyParameter["in"] = "path";
    segmentStateKeyParameter["required"] = true;
    segmentStateKeyParameter["schema"].to<JsonObject>()["type"] = "string";
    http_openapi_support::addJsonResponse(segmentStateItemGet, "200", "Rendering segment state response.",
                                          "SegmentStateResponse");
    http_openapi_support::addProblemResponse(segmentStateItemGet, "404", "Rendering segment state not found.");

    const bool capabilitiesOk = accessor->registerRoute("/api/rendering/output-capabilities", capabilitiesDoc);
    const bool outputsOk = accessor->registerRoute("/api/rendering/outputs", outputsDoc);
    const bool outputItemOk = accessor->registerRoute("/api/rendering/outputs/{outputKey}", outputItemDoc);
    const bool segmentDefinitionsItemOk =
        accessor->registerRoute("/api/rendering/segment-definitions/{segmentKey}", segmentDefinitionsItemDoc);
    const bool segmentStatesOk = accessor->registerRoute("/api/rendering/segment-states", segmentStatesDoc);
    const bool segmentsOverviewOk = accessor->registerRoute("/api/rendering/segments/overview", segmentsOverviewDoc);
    const bool segmentStateItemOk =
        accessor->registerRoute("/api/rendering/segment-states/{segmentKey}", segmentStateItemDoc);
    return schemasOk && capabilitiesOk && outputsOk && outputItemOk && segmentDefinitionsItemOk && segmentStatesOk &&
           segmentsOverviewOk && segmentStateItemOk;
}

} // namespace lumalink