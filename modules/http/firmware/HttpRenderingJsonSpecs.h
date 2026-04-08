#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <vector>

#include <json.h>

#include "config/RenderingConfigs.h"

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

struct SegmentDefinitionResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SegmentDefinitionConfig segment;

    [[nodiscard]] bool operator==(const SegmentDefinitionResponse& other) const = default;
};

struct SegmentsOverviewItem
{
    SegmentDefinitionConfig segment;
    bool active = false;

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

struct SegmentDefinitionRequest
{
    SegmentDefinitionConfig segment;

    [[nodiscard]] bool operator==(const SegmentDefinitionRequest& other) const = default;
};

using OutputDefinitionSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"outputKey", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"title", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"type", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"length", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"config", lumalink::json::spec::any<>>>;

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
    lumalink::json::spec::object<lumalink::json::spec::field<"title", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"segmentKey", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"curated", lumalink::json::spec::boolean<>>,
                                 lumalink::json::spec::field<"runs", lumalink::json::spec::array_of<SegmentRunSpec>>>;

using SegmentDefinitionRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"segment", SegmentDefinitionSpec>>;

using SegmentDefinitionResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"segment", SegmentDefinitionSpec>>;

using SegmentsOverviewItemSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"segment", SegmentDefinitionSpec>,
                                 lumalink::json::spec::field<"active", lumalink::json::spec::boolean<>>>;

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

} // namespace lumalink::http_rendering_json