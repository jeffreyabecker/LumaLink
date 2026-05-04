#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <LumaWave.h>

#include <LumaLinkJson.h>
#include "render/RenderPipeline.h"

namespace lumalink::render_stream
{


struct SegmentSnapshot
{
    std::string segmentKey;
    std::vector<uint32_t> pixels;
};

struct SnapshotState
{
    uint64_t sequence = 0;
    std::vector<SegmentSnapshot> segments;
};



} // namespace lumalink::render_stream