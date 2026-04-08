#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

namespace lumalink::render_stream_json
{

struct RenderSnapshotSegment
{
    std::string segmentKey;
    bool enabled = true;
    std::string renderMode;
    uint32_t nextEligibleFrameIndex = 0;
    std::vector<std::string> outputKeys;
    JsonVariantConst pixels;
};

struct RenderSnapshotEnvelope
{
    std::string type;
    uint64_t sequence = 0;
    std::vector<RenderSnapshotSegment> segments;
};

using RenderSnapshotSegmentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segmentKey", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"renderMode", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"nextEligibleFrameIndex", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"outputKeys", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"pixels", lumalink::json::spec::any<>>>;

using RenderSnapshotEnvelopeSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"type", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"sequence", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<RenderSnapshotSegmentSpec>>>;

} // namespace lumalink::render_stream_json