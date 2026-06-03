#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "colors/Color.h"

namespace lumalink::render_stream
{

struct CapturedSegment
{
    std::string key{};
    uint32_t pixelCount = 0;
    std::vector<lw::Color> pixels{};
};

struct CapturedFrame
{
    uint32_t tick = 0;
    std::vector<CapturedSegment> segments{};
};

} // namespace lumalink::render_stream
