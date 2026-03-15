#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace PicoLED
{

struct SegmentRunConfig
{
    std::string outputKey;
    uint32_t physicalStart = 0;
    uint32_t physicalLength = 0;
};

struct SegmentDefinitionConfig
{
    std::string title;
    std::string key;
    std::vector<SegmentRunConfig> runs;
};

struct SegmentConfig
{
    std::vector<SegmentDefinitionConfig> segments;
};

} // namespace PicoLED