#include "modules/http/firmware/HttpRenderingReadController.h"

#include "modules/http/firmware/HttpRenderingSerialization.h"

#include <httpadv/v1/routing/HandlerMatcher.h>

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using ParameterizedUri = httpadv::v1::routing::ParameterizedUri;
using RouteParameters = httpadv::v1::handlers::RouteParameters;
using GetWithoutParams = HttpServerAdvanced::GetRequest::InvocationWithoutParams;

using namespace HttpRenderingSerialization;

} // namespace

HttpRenderingReadController::HttpRenderingReadController(const HttpRenderingReadService& service)
    : service_(service)
{
}

HttpServerAdvanced::HandlerResult HttpRenderingReadController::getOutputCapabilities() const
{
    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), makeOutputCapabilitiesDocument(service_.outputFactory()));
}

HttpServerAdvanced::HandlerResult HttpRenderingReadController::listOutputs() const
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

    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpRenderingReadController::getOutput(std::string_view outputKey) const
{
    const HttpRenderingLookupResult<OutputDefinition> output = service_.findOutput(outputKey);
    if (output.outcome != HttpRenderingLookupOutcome::Ok || output.value == nullptr)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                               "Requested output definition was not found");
    }

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = output.stateVersion;
    JsonObject outputJson = root["output"].to<JsonObject>();
    writeOutputDefinition(outputJson, *output.value);
    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpRenderingReadController::getSegmentDefinition(std::string_view segmentKey) const
{
    const HttpRenderingLookupResult<SegmentDefinitionConfig> segment = service_.findSegmentDefinition(segmentKey);
    if (segment.outcome != HttpRenderingLookupOutcome::Ok || segment.value == nullptr)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                               "Requested segment definition was not found");
    }

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = segment.stateVersion;
    JsonObject segmentJson = root["segment"].to<JsonObject>();
    writeSegmentDefinition(segmentJson, *segment.value);
    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpRenderingReadController::listSegmentStates() const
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

    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpRenderingReadController::getSegmentsOverview() const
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

        const HttpRenderingLookupResult<ConfiguredRenderSegmentState> activeState = service_.findSegmentState(definition.key);
        item["active"] = activeState.outcome == HttpRenderingLookupOutcome::Ok && activeState.value != nullptr;
        if (activeState.value != nullptr)
        {
            JsonObject activeStateJson = item["activeState"].to<JsonObject>();
            writeSegmentState(activeStateJson, *activeState.value);
        }
    }

    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpRenderingReadController::getSegmentState(std::string_view segmentKey) const
{
    const HttpRenderingLookupResult<ConfiguredRenderSegmentState> segment = service_.findSegmentState(segmentKey);
    if (segment.outcome != HttpRenderingLookupOutcome::Ok || segment.value == nullptr)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                               "Requested segment state was not found");
    }

    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = segment.stateVersion;
    JsonObject segmentJson = root["segment"].to<JsonObject>();
    writeSegmentState(segmentJson, *segment.value);
    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

bool HttpRenderingReadController::registerRoutes(HttpServerConfig& httpConfig)
{
    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/output-capabilities",
            GetWithoutParams([this](HttpRequestContext&)
                             {
                                 return getOutputCapabilities();
                             }))
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/outputs",
            GetWithoutParams([this](HttpRequestContext&)
                             {
                                 return listOutputs();
                             }))
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/outputs/:outputKey"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                return getOutput(params.at("outputKey"));
            })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                return getSegmentDefinition(params.at("segmentKey"));
            })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segment-states",
            GetWithoutParams([this](HttpRequestContext&)
                             {
                                 return listSegmentStates();
                             }))
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segments/overview",
            GetWithoutParams([this](HttpRequestContext&)
                             {
                                 return getSegmentsOverview();
                             }))
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                return getSegmentState(params.at("segmentKey"));
            })
        .allowMethods("GET");

    return true;
}

bool HttpRenderingReadController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    DynamicJsonDocument doc(1024);
    JsonObject root = doc.to<JsonObject>();
    JsonObject paths = root.createNestedObject("paths");

    paths.createNestedObject("/api/rendering/output-capabilities").createNestedObject("get")["operationId"] =
        "getRenderingOutputCapabilities";
    paths.createNestedObject("/api/rendering/outputs").createNestedObject("get")["operationId"] = "getRenderingOutputs";
    paths.createNestedObject("/api/rendering/outputs/{outputKey}").createNestedObject("get")["operationId"] =
        "getRenderingOutput";

    String out;
    serializeJson(doc, out);
    accessor->registerRoute("/api/rendering/output-capabilities", out.c_str());
    accessor->registerRoute("/api/rendering/outputs", out.c_str());
    accessor->registerRoute("/api/rendering/outputs/{outputKey}", out.c_str());
    return true;
}

} // namespace PicoLED