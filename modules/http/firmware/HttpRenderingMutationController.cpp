#include "modules/http/firmware/HttpRenderingMutationController.h"

#include <optional>
#include <string>
#include <vector>

#include "modules/http/firmware/HttpRenderingSerialization.h"
#include "render/OutputJson.h"

#include <httpadv/v1/routing/HandlerMatcher.h>

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using ParameterizedUri = httpadv::v1::routing::ParameterizedUri;
using RouteParameters = httpadv::v1::handlers::RouteParameters;

using namespace HttpRenderingSerialization;

[[nodiscard]] HttpServerAdvanced::HandlerResult missingSegmentStateResponse(std::string_view message)
{
    return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found", std::string(message));
}

} // namespace

HttpRenderingMutationController::HttpRenderingMutationController(RenderingManager& renderingManager)
    : renderingManager_(renderingManager)
{
}

bool HttpRenderingMutationController::registerRoutes(HttpServerConfig& httpConfig)
{
    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/outputs/:outputKey"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                const std::string outputKeyValue = params.at("outputKey");
                if (findOutput(renderingManager_, outputKeyValue) == nullptr)
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                                           "Requested output definition was not found");
                }

                const uint32_t previousStateVersion = renderingManager_.stateVersion();
                if (!renderingManager_.removeOutput(outputKeyValue))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Output definition could not be removed by the rendering manager");
                }

                return mutationResponse("deleted", renderingManager_.stateVersion(), previousStateVersion);
            })
        .allowMethods("DELETE");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/outputs",
            [this](HttpRequestContext&, JsonDocument&& body)
            {
                const uint32_t previousStateVersion = renderingManager_.stateVersion();
                OutputDefinition output;
                std::string error;
                if (!parseOutputDefinitionRequest(body, output, error))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                           std::move(error));
                }

                const std::string outputKeyValue(outputKey(output));
                const bool existed = findOutput(renderingManager_, outputKeyValue) != nullptr;
                if (!renderingManager_.addOutput(std::move(output)))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Output definition was rejected by the rendering manager");
                }

                return mutationResponse(existed ? "updated" : "created", renderingManager_.stateVersion(),
                                        previousStateVersion);
            })
        .allowMethods("POST");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                const std::string segmentKey = params.at("segmentKey");
                if (findSegmentDefinition(renderingManager_, segmentKey) == nullptr)
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                                           "Requested segment definition was not found");
                }

                const uint32_t previousStateVersion = renderingManager_.stateVersion();
                if (!renderingManager_.removeSegmentDefinition(segmentKey))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Segment definition could not be removed by the rendering manager");
                }

                return mutationResponse("deleted", renderingManager_.stateVersion(), previousStateVersion);
            })
        .allowMethods("DELETE");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/segment-definitions",
            [this](HttpRequestContext&, JsonDocument&& body)
            {
                const uint32_t previousStateVersion = renderingManager_.stateVersion();
                SegmentDefinitionConfig segment;
                std::string error;
                if (!parseSegmentDefinitionRequest(body, segment, error))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                           std::move(error));
                }

                const bool existed = findSegmentDefinition(renderingManager_, segment.key) != nullptr;
                if (!renderingManager_.addSegmentDefinition(std::move(segment)))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Segment definition was rejected by the rendering manager");
                }

                return mutationResponse(existed ? "updated" : "created", renderingManager_.stateVersion(),
                                        previousStateVersion);
            })
        .allowMethods("POST");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey"),
            [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&&)
            {
                const std::string segmentKey = params.at("segmentKey");
                if (!isSegmentKeyAllowed(renderingManager_, segmentKey))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                                           "Requested segment key is not defined in the current rendering topology");
                }

                if (findEffectiveSegment(renderingManager_, segmentKey) != nullptr)
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                ConfiguredRenderSegmentState segment;
                segment.segmentKey = segmentKey;
                const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
                if (!renderingManager_.stageSegment(std::move(segment)))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Segment-state upsert was rejected by the rendering manager");
                }

                return mutationResponse("created", effectiveStateVersion(renderingManager_), previousStateVersion);
            })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                const std::string segmentKey = params.at("segmentKey");
                if (!isSegmentKeyAllowed(renderingManager_, segmentKey))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::NotFound(), "not_found",
                                           "Requested segment key is not defined in the current rendering topology");
                }

                if (findEffectiveSegment(renderingManager_, segmentKey) == nullptr)
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
                if (!renderingManager_.stageRemoveSegment(segmentKey))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Segment-state removal was rejected by the rendering manager");
                }

                return mutationResponse("deleted", effectiveStateVersion(renderingManager_), previousStateVersion);
            })
        .allowMethods("DELETE");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/render-mode"),
            [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
            {
                const std::string segmentKey = params.at("segmentKey");
                const ConfiguredRenderSegmentState* current = findEffectiveSegment(renderingManager_, segmentKey);
                if (current == nullptr)
                {
                    return missingSegmentStateResponse(
                        "Segment state must exist before its render mode can be changed");
                }

                SegmentRenderMode renderMode;
                const std::string_view renderModeValue = body["renderMode"] | "";
                if (!tryParseSegmentRenderMode(renderModeValue, renderMode))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                           "Field 'renderMode' must be one of off, effect, or external");
                }

                if (current->renderMode == renderMode)
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
                if (!renderingManager_.stageSegmentRenderMode(segmentKey, renderMode))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Render mode update was rejected by the rendering manager");
                }

                return mutationResponse("updated", effectiveStateVersion(renderingManager_), previousStateVersion);
            })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/enabled"),
            [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
            {
                const std::string segmentKey = params.at("segmentKey");
                const ConfiguredRenderSegmentState* current = findEffectiveSegment(renderingManager_, segmentKey);
                if (current == nullptr)
                {
                    return missingSegmentStateResponse(
                        "Segment state must exist before its enabled state can be changed");
                }

                if (body["enabled"].isNull())
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                           "Field 'enabled' is required");
                }

                const bool enabled = body["enabled"] | false;
                if (current->enabled == enabled)
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
                if (!renderingManager_.stageSegmentEnabled(segmentKey, enabled))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Enabled-state update was rejected by the rendering manager");
                }

                return mutationResponse("updated", effectiveStateVersion(renderingManager_), previousStateVersion);
            })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/palette"),
            [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
            {
                const std::string segmentKey = params.at("segmentKey");
                const ConfiguredRenderSegmentState* current = findEffectiveSegment(renderingManager_, segmentKey);
                if (current == nullptr)
                {
                    return missingSegmentStateResponse("Segment state must exist before its palette can be changed");
                }

                const std::string paletteSource = body["paletteSource"] | "";
                if (paletteSource.empty())
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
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
                        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                               "Palette parameters must contain 'id' and 'value'");
                    }

                    paletteParameters.push_back(std::move(parameter));
                }

                if (current->paletteSource == paletteSource && current->paletteParameters == paletteParameters)
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
                if (!renderingManager_.stageSegmentPalette(segmentKey, paletteSource, paletteParameters))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Palette update was rejected by the rendering manager");
                }

                return mutationResponse("updated", effectiveStateVersion(renderingManager_), previousStateVersion);
            })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/display"),
            [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
            {
                const std::string segmentKey = params.at("segmentKey");
                if (findEffectiveSegment(renderingManager_, segmentKey) == nullptr)
                {
                    return missingSegmentStateResponse("Segment state must exist before direct display can be written");
                }

                std::vector<Color> colors;
                std::string error;
                if (!parseDisplayColorsRequest(body, colors, error))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                           std::move(error));
                }

                if (!renderingManager_.setSegmentDisplay(segmentKey, std::move(colors)))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Direct display update was rejected by the rendering manager");
                }

                return mutationResponse("updated", effectiveStateVersion(renderingManager_));
            })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/effect-stages"),
            [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
            {
                const std::string segmentKey = params.at("segmentKey");
                const ConfiguredRenderSegmentState* current = findEffectiveSegment(renderingManager_, segmentKey);
                if (current == nullptr)
                {
                    return missingSegmentStateResponse(
                        "Segment state must exist before its effect stages can be replaced");
                }

                std::vector<ConfiguredRenderEffectStage> effectStages;
                JsonArrayConst stages = body["effectStages"].as<JsonArrayConst>();
                effectStages.reserve(stages.size());
                for (JsonVariantConst stageValue : stages)
                {
                    ConfiguredRenderEffectStage stage;
                    if (!parseEffectStage(stageValue.as<JsonObjectConst>(), stage))
                    {
                        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                               "Each effect stage must contain 'effectId' and valid parameters");
                    }

                    effectStages.push_back(std::move(stage));
                }

                if (current->effectStages == effectStages)
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
                if (!renderingManager_.stageSegmentEffectStages(segmentKey, effectStages))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Effect-stage replacement was rejected by the rendering manager");
                }

                return mutationResponse("updated", effectiveStateVersion(renderingManager_), previousStateVersion);
            })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/effect-stages/:stageIndex"),
            [this](HttpRequestContext&, RouteParameters&& params)
            {
                const std::string segmentKey = params.at("segmentKey");
                const ConfiguredRenderSegmentState* current = findEffectiveSegment(renderingManager_, segmentKey);
                if (current == nullptr)
                {
                    return missingSegmentStateResponse(
                        "Segment state must exist before an effect stage can be removed");
                }

                const std::optional<uint32_t> stageIndex = parseUint32(params.at("stageIndex"));
                if (!stageIndex.has_value())
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                           "Route parameter 'stageIndex' must be an unsigned integer");
                }

                if (*stageIndex >= current->effectStages.size())
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
                if (!renderingManager_.stageRemoveSegmentEffectStage(segmentKey, *stageIndex))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Effect-stage removal was rejected by the rendering manager");
                }

                return mutationResponse("deleted", effectiveStateVersion(renderingManager_), previousStateVersion);
            })
        .allowMethods("DELETE");

    httpConfig
        .on<HttpServerAdvanced::Json>(
            ParameterizedUri("/api/rendering/segment-states/:segmentKey/effect-stages/:stageIndex"),
            [this](HttpRequestContext&, RouteParameters&& params, JsonDocument&& body)
            {
                const std::string segmentKey = params.at("segmentKey");
                const ConfiguredRenderSegmentState* current = findEffectiveSegment(renderingManager_, segmentKey);
                if (current == nullptr)
                {
                    return missingSegmentStateResponse(
                        "Segment state must exist before an effect stage can be changed");
                }

                const std::optional<uint32_t> stageIndex = parseUint32(params.at("stageIndex"));
                if (!stageIndex.has_value())
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                           "Route parameter 'stageIndex' must be an unsigned integer");
                }

                ConfiguredRenderEffectStage effectStage;
                if (!parseEffectStage(body["effectStage"].as<JsonObjectConst>(), effectStage))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                                           "Field 'effectStage' is required and must be valid");
                }

                if (*stageIndex < current->effectStages.size() && current->effectStages[*stageIndex] == effectStage)
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
                if (!renderingManager_.stageSegmentEffectStage(segmentKey, *stageIndex, std::move(effectStage)))
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Effect-stage update was rejected by the rendering manager");
                }

                return mutationResponse("updated", effectiveStateVersion(renderingManager_), previousStateVersion);
            })
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/draft/apply",
            [this](HttpRequestContext&)
            {
                if (!renderingManager_.hasStagedSegments())
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                const uint32_t previousStateVersion = renderingManager_.stateVersion();
                if (!renderingManager_.applyStagedSegments())
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Rendering draft could not be applied");
                }

                return mutationResponse("applied", renderingManager_.stateVersion(), previousStateVersion);
            })
        .allowMethods("POST");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/draft/discard",
            [this](HttpRequestContext&)
            {
                if (!renderingManager_.hasStagedSegments())
                {
                    return mutationResponse("noChange", effectiveStateVersion(renderingManager_));
                }

                const uint32_t previousStateVersion = renderingManager_.stagedStateVersion();
                if (!renderingManager_.discardStagedSegments())
                {
                    return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                                           "Rendering draft could not be discarded");
                }

                return mutationResponse("discarded", effectiveStateVersion(renderingManager_), previousStateVersion);
            })
        .allowMethods("POST");

    return true;
}

} // namespace PicoLED