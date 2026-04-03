#include "modules/http/firmware/HttpRenderingReadController.h"

#include <string>

#include "modules/http/firmware/HttpRenderingSerialization.h"

#include <httpadv/v1/routing/HandlerMatcher.h>

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using ParameterizedUri = httpadv::v1::routing::ParameterizedUri;
using RouteParameters = httpadv::v1::handlers::RouteParameters;

using namespace HttpRenderingSerialization;

} // namespace

HttpRenderingReadController::HttpRenderingReadController(RenderingManager& renderingManager,
                                                         OutputFactory& outputFactory)
    : renderingManager_(renderingManager), outputFactory_(outputFactory)
{
}

bool HttpRenderingReadController::registerRoutes(HttpServerConfig& httpConfig)
{
    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/rendering/output-capabilities",
                                            [this](HttpRequestContext&)
                                            {
                                                return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(),
                                                                    makeOutputCapabilitiesDocument(outputFactory_));
                                            })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/outputs",
            [this](HttpRequestContext&)
            {
                JsonDocument response;
                JsonObject root = response.to<JsonObject>();
                root["schemaVersion"] = HttpApiSchemaVersion;
                root["stateVersion"] = renderingManager_.stateVersion();

                JsonArray outputs = root["outputs"].to<JsonArray>();
                for (const OutputDefinition& output : renderingManager_.outputsConfig().outputs)
                {
                    JsonObject outputJson = outputs.add<JsonObject>();
                    writeOutputDefinition(outputJson, output);
                }

                return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
            })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/outputs/:outputKey"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                const std::string outputKeyValue = params.at("outputKey");
                const OutputDefinition* output = findOutput(renderingManager_, outputKeyValue);
                if (output == nullptr)
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                                           "Requested output definition was not found");
                }

                JsonDocument response;
                JsonObject root = response.to<JsonObject>();
                root["schemaVersion"] = HttpApiSchemaVersion;
                root["stateVersion"] = renderingManager_.stateVersion();
                JsonObject outputJson = root["output"].to<JsonObject>();
                writeOutputDefinition(outputJson, *output);
                return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
            })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                const std::string segmentKey = params.at("segmentKey");
                const SegmentDefinitionConfig* segment = findSegmentDefinition(renderingManager_, segmentKey);
                if (segment == nullptr)
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                                           "Requested segment definition was not found");
                }

                JsonDocument response;
                JsonObject root = response.to<JsonObject>();
                root["schemaVersion"] = HttpApiSchemaVersion;
                root["stateVersion"] = renderingManager_.stateVersion();
                JsonObject segmentJson = root["segment"].to<JsonObject>();
                writeSegmentDefinition(segmentJson, *segment);
                return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
            })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segment-states",
            [this](HttpRequestContext&)
            {
                JsonDocument response;
                JsonObject root = response.to<JsonObject>();
                root["schemaVersion"] = HttpApiSchemaVersion;
                root["stateVersion"] = effectiveStateVersion(renderingManager_);

                JsonArray segments = root["segments"].to<JsonArray>();
                for (const ConfiguredRenderSegmentState& segment : renderingManager_.effectiveSegments())
                {
                    JsonObject segmentJson = segments.add<JsonObject>();
                    writeSegmentState(segmentJson, segment);
                }

                return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
            })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segments/overview",
            [this](HttpRequestContext&)
            {
                JsonDocument response;
                JsonObject root = response.to<JsonObject>();
                root["schemaVersion"] = HttpApiSchemaVersion;
                root["stateVersion"] = effectiveStateVersion(renderingManager_);

                JsonArray segments = root["segments"].to<JsonArray>();
                for (const SegmentDefinitionConfig& definition : renderingManager_.segmentConfig().segments)
                {
                    JsonObject item = segments.add<JsonObject>();
                    JsonObject segmentJson = item["segment"].to<JsonObject>();
                    writeSegmentDefinition(segmentJson, definition);

                    const ConfiguredRenderSegmentState* activeState =
                        findEffectiveSegment(renderingManager_, definition.key);
                    item["active"] = activeState != nullptr;
                    if (activeState != nullptr)
                    {
                        JsonObject activeStateJson = item["activeState"].to<JsonObject>();
                        writeSegmentState(activeStateJson, *activeState);
                    }
                }

                return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
            })
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                const std::string segmentKey = params.at("segmentKey");
                const ConfiguredRenderSegmentState* segment = findEffectiveSegment(renderingManager_, segmentKey);
                if (segment == nullptr)
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                                           "Requested segment state was not found");
                }

                JsonDocument response;
                JsonObject root = response.to<JsonObject>();
                root["schemaVersion"] = HttpApiSchemaVersion;
                root["stateVersion"] = effectiveStateVersion(renderingManager_);
                JsonObject segmentJson = root["segment"].to<JsonObject>();
                writeSegmentState(segmentJson, *segment);
                return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
            })
        .allowMethods("GET");

    return true;
}

} // namespace PicoLED