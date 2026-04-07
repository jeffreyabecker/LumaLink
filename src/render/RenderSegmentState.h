#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"
#include "render/RenderStateTypes.h"

namespace lumalink
{

struct RenderSegmentState
{
    std::string segmentKey{};
    std::vector<std::string_view> outputKeys{};
    bool enabled = true;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    RuntimePaletteHandle palette{};
    std::vector<render::BaseEffectPtr> effectStages{};
    lw::PixelView<lw::Color> pixels;
    uint32_t renderedFrames = 0;
    uint32_t nextEligibleFrameIndex = 0;
    uint32_t lastRenderedTickIndex = 0;
    bool offPixelsCleared = false;

    struct FrameRenderResult
    {
        bool rendered = false;
        bool outputShowNeeded = false;
    };

    [[nodiscard]] FrameRenderResult renderDueFrame(uint32_t tickIndex);
};

} // namespace lumalink