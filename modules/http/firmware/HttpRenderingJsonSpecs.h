#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "config/RenderingConfigs.h"
#include "module/OutputTypeDescriptorJsonSpecs.h"
#include "modules/outputs/firmware/OutputConfigJsonSpecs.h"
#include "render/RenderStateTypesJsonSpecs.h"

namespace lumalink::http_rendering_json
{

struct SegmentRenderModeRequest
{
    std::string renderMode;

    [[nodiscard]] bool operator==(const SegmentRenderModeRequest& other) const = default;
};

struct SegmentEnabledRequest
{
    bool enabled = false;

    [[nodiscard]] bool operator==(const SegmentEnabledRequest& other) const = default;
};

struct SegmentPaletteRequest
{
    std::string paletteSource;
    std::vector<RenderPaletteParameterDto> paletteParameters;

    [[nodiscard]] bool operator==(const SegmentPaletteRequest& other) const = default;
};

using OutputDefinitionSpec = output_config_json::OutputConfigUnionSpec;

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

using SegmentsOverviewItemSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"segment", SegmentDefinitionSpec>,
                                 lumalink::json::spec::field<"active", lumalink::json::spec::boolean<>>>;

using SegmentsOverviewSpec = lumalink::json::spec::array_of<SegmentsOverviewItemSpec>;

using OutputCapabilitySpec = lumalink::OutputCapabilitySpec;

using OutputCapabilitiesSpec = lumalink::json::spec::array_of<OutputCapabilitySpec>;

using SegmentRenderModeRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"renderMode", lumalink::json::spec::string<>>>;

using SegmentEnabledRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>>;

using SegmentPaletteRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"paletteSource", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"paletteParameters", lumalink::json::spec::array_of<NamedValueSpec>>>;

} // namespace lumalink::http_rendering_json