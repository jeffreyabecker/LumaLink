#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "render/BaseEffect.h"
#include "render/RenderStateTypes.h"

namespace PicoLED
{

using RenderStateConfigParameterValue = Render::EffectParameterValue;

struct RenderEffectParameterConfig
{
    std::string id;
    RenderStateConfigParameterValue value = int32_t{0};

    [[nodiscard]] bool operator==(const RenderEffectParameterConfig& other) const = default;
};

using RenderPaletteParameterConfig = RenderEffectParameterConfig;

struct RenderEffectStageConfig
{
    std::string effectId;
    std::vector<RenderEffectParameterConfig> parameters;
    bool enabled = true;

    [[nodiscard]] bool operator==(const RenderEffectStageConfig& other) const = default;
};

struct SegmentRenderStateConfig
{
    std::string segmentKey;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource{};
    std::vector<RenderPaletteParameterConfig> paletteParameters;
    std::vector<RenderEffectStageConfig> effectStages;

    [[nodiscard]] bool operator==(const SegmentRenderStateConfig& other) const
    {
        return segmentKey == other.segmentKey && renderMode == other.renderMode &&
               paletteSource == other.paletteSource && paletteParameters == other.paletteParameters &&
               effectStages == other.effectStages;
    }
};

struct RenderStateConfig
{
    std::vector<SegmentRenderStateConfig> segments;

    [[nodiscard]] bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }
};

} // namespace PicoLED