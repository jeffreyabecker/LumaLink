#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <json.h>

#include "config/ConfigJsonSpecs.h"
#include "kernel/EffectRegistrationJsonSpecs.h"
#include "modules/http/firmware/HttpFoundationJsonSpecs.h"
#include "render/RenderStateTypesJsonSpecs.h"

namespace lumalink::http_rendering_json
{

struct OutputDefinitionView
{
    std::string outputKey;
    std::string title;
    std::string type;
    uint32_t length = 0;
    JsonVariantConst config;
};

struct OutputDefinitionRequest
{
    OutputDefinitionView output;
};

struct OutputsResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<OutputDefinitionView> outputs;
};

struct OutputResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    OutputDefinitionView output;
};

struct SegmentRun
{
    std::string outputKey;
    uint32_t pixelStart = 0;
    uint32_t pixelLength = 0;

    [[nodiscard]] bool operator==(const SegmentRun& other) const = default;
};

struct SegmentDefinitionView
{
    std::string segmentKey;
    std::string title;
    bool curated = false;
    std::vector<SegmentRun> runs;

    [[nodiscard]] bool operator==(const SegmentDefinitionView& other) const = default;
};

struct SegmentDefinitionRequest
{
    SegmentDefinitionView segment;

    [[nodiscard]] bool operator==(const SegmentDefinitionRequest& other) const = default;
};

struct SegmentDefinitionResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SegmentDefinitionView segment;

    [[nodiscard]] bool operator==(const SegmentDefinitionResponse& other) const = default;
};

struct ConfiguredRenderEffectStage
{
    std::string effectId;
    bool enabled = true;
    std::vector<NamedValue<render::EffectParameterValue>> parameters;

    [[nodiscard]] bool operator==(const ConfiguredRenderEffectStage& other) const = default;
};

struct SegmentState
{
    std::string segmentKey;
    bool enabled = true;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource;
    std::vector<NamedValue<render::EffectParameterValue>> paletteParameters;
    std::vector<ConfiguredRenderEffectStage> effectStages;

    [[nodiscard]] bool operator==(const SegmentState& other) const = default;
};

struct SegmentStateResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SegmentState segment;

    [[nodiscard]] bool operator==(const SegmentStateResponse& other) const = default;
};

struct SegmentStatesResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<SegmentState> segments;

    [[nodiscard]] bool operator==(const SegmentStatesResponse& other) const = default;
};

struct SegmentsOverviewItem
{
    SegmentDefinitionView segment;
    bool active = false;
    std::optional<SegmentState> activeState = std::nullopt;

    [[nodiscard]] bool operator==(const SegmentsOverviewItem& other) const = default;
};

struct SegmentsOverviewResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<SegmentsOverviewItem> segments;

    [[nodiscard]] bool operator==(const SegmentsOverviewResponse& other) const = default;
};

struct OutputCapability
{
    std::string type;
    std::string description;
    JsonVariantConst configSchema;
    std::vector<std::string> resourceHints;
};

struct OutputCapabilitiesResponse
{
    uint32_t schemaVersion = 1;
    uint32_t capabilityVersion = 1;
    std::vector<OutputCapability> capabilities;
};

struct SegmentRenderModeRequest
{
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;

    [[nodiscard]] bool operator==(const SegmentRenderModeRequest& other) const = default;
};

struct SegmentEnabledRequest
{
    bool enabled = true;

    [[nodiscard]] bool operator==(const SegmentEnabledRequest& other) const = default;
};

struct SegmentPaletteRequest
{
    std::string paletteSource;
    std::vector<NamedValue<render::EffectParameterValue>> paletteParameters;

    [[nodiscard]] bool operator==(const SegmentPaletteRequest& other) const = default;
};

struct SegmentDisplayRequest
{
    std::string colors;

    [[nodiscard]] bool operator==(const SegmentDisplayRequest& other) const = default;
};

struct SegmentEffectStagesRequest
{
    std::vector<ConfiguredRenderEffectStage> effectStages;

    [[nodiscard]] bool operator==(const SegmentEffectStagesRequest& other) const = default;
};

struct SegmentEffectStageRequest
{
    ConfiguredRenderEffectStage effectStage;

    [[nodiscard]] bool operator==(const SegmentEffectStageRequest& other) const = default;
};

using OutputDefinitionSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"outputKey", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"title", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"type", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"length", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"config", lumalink::json::spec::any<>>>;

using OutputDefinitionRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"output", OutputDefinitionSpec>>;

using OutputsResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"outputs", lumalink::json::spec::array_of<OutputDefinitionSpec>>>;

using OutputResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"output", OutputDefinitionSpec>>;

using SegmentRunSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"outputKey", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"pixelStart", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"pixelLength", lumalink::json::spec::integer<>>>;

using SegmentDefinitionSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"segmentKey", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"title", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"curated", lumalink::json::spec::boolean<>>,
                                 lumalink::json::spec::field<"runs", lumalink::json::spec::array_of<SegmentRunSpec>>>;

using SegmentDefinitionRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"segment", SegmentDefinitionSpec>>;

using SegmentDefinitionResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"segment", SegmentDefinitionSpec>>;

using ConfiguredRenderEffectStageSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"effectId", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<lumalink::NamedValueSpec>>>;

using SegmentStateSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segmentKey", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"renderMode", SegmentRenderModeSpec>,
    lumalink::json::spec::field<"paletteSource", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"paletteParameters", lumalink::json::spec::array_of<lumalink::NamedValueSpec>>,
    lumalink::json::spec::field<"effectStages", lumalink::json::spec::array_of<ConfiguredRenderEffectStageSpec>>>;

using SegmentStateResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"segment", SegmentStateSpec>>;

using SegmentStatesResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<SegmentStateSpec>>>;

using SegmentsOverviewItemSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segment", SegmentDefinitionSpec>,
    lumalink::json::spec::field<"active", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"activeState", lumalink::json::spec::optional<SegmentStateSpec>>>;

using SegmentsOverviewResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<SegmentsOverviewItemSpec>>>;

using OutputCapabilitySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"type", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"configSchema", lumalink::json::spec::any<>>,
    lumalink::json::spec::field<"resourceHints", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using OutputCapabilitiesResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"capabilityVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"capabilities", lumalink::json::spec::array_of<OutputCapabilitySpec>>>;

using SegmentRenderModeRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"renderMode", SegmentRenderModeSpec>>;

using SegmentEnabledRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>>;

using SegmentPaletteRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"paletteSource", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"paletteParameters", lumalink::json::spec::array_of<lumalink::NamedValueSpec>>>;

using SegmentDisplayRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"colors", lumalink::json::spec::string<>>>;

using SegmentEffectStagesRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"effectStages", lumalink::json::spec::array_of<ConfiguredRenderEffectStageSpec>>>;

using SegmentEffectStageRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"effectStage", ConfiguredRenderEffectStageSpec>>;

} // namespace lumalink::http_rendering_json