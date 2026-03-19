#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"
#include "render/RenderStateTypes.h"

namespace PicoLED
{

struct RenderSegmentState
{
    std::string segmentKey{};
    std::vector<std::string_view> outputKeys{};
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    RuntimePaletteHandle palette{};
    std::vector<Render::BaseEffectPtr> effectStages{};
    PicoLED::PixelView pixels;
    uint32_t renderedFrames = 0;
    uint32_t nextEligibleFrameIndex = 0;
    uint32_t lastRenderedCadenceIndex = 0;
    bool offPixelsCleared = false;

    struct FrameRenderResult
    {
        bool rendered = false;
        bool outputShowNeeded = false;
    };

    [[nodiscard]] FrameRenderResult renderDueFrame(uint32_t cadenceIndex, uint32_t cadenceQuantumMs = 1U);
};

} // namespace PicoLED