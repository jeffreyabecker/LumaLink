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

struct SegmentsOverviewItem
{
    SegmentDefinitionConfig segment;
    bool active = false;

    [[nodiscard]] bool operator==(const SegmentsOverviewItem& other) const = default;
};

struct OutputCapability
{
    std::string type;
    std::string description;
    JsonVariantConst configSchema;
    std::vector<std::string> resourceHints;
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

using OutputDefinitionListSpec = lumalink::json::spec::array_of<OutputDefinitionSpec>;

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

using SegmentsOverviewItemSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"segment", SegmentDefinitionSpec>,
                                 lumalink::json::spec::field<"active", lumalink::json::spec::boolean<>>>;

using SegmentsOverviewSpec = lumalink::json::spec::array_of<SegmentsOverviewItemSpec>;

using OutputCapabilitySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"type", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"configSchema", lumalink::json::spec::any<>>,
    lumalink::json::spec::field<"resourceHints", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using OutputCapabilitiesSpec = lumalink::json::spec::array_of<OutputCapabilitySpec>;

} // namespace lumalink::http_rendering_json