#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "ColorTypes.h"
#include "render/EffectTimingContext.h"
#include "render/RuntimePaletteTypes.h"

namespace PicoLED::Render
{

using EffectParameterValue = std::variant<int32_t, float, bool, std::string>;

class BaseEffect
{
  public:
    virtual ~BaseEffect() = default;

    [[nodiscard]] virtual uint32_t typeCode() const = 0;

    virtual void resetRuntimeState()
    {
        renderedFrames_ = 0;
        lastRenderSequence_ = 0;
        initialized_ = false;
    }
    virtual void syncTo(BaseEffect& target) const
    {
        if (this == &target || typeCode() != target.typeCode())
        {
            return;
        }

        syncRuntimeStateTo(target);
    }
    virtual void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) {}

    void render(PixelView& pixels, RuntimePaletteInterface& palette, const EffectTimingContext& timingContext)
    {
        if (!initialized_)
        {
            initialized_ = true;
            onBegin(pixels, palette);
        }

        renderEffect(pixels, palette, timingContext);

        lastRenderSequence_ = timingContext.renderSequence;
        ++renderedFrames_;
    }

    // Returns the number of cadence ticks to wait before the next eligible render.
    // The default implementation returns 1 (render every tick).
    // Skip-safe effects override this to return a rate-derived hint for efficiency.
    [[nodiscard]] virtual uint32_t computeScheduleHint(const EffectTimingContext&) const { return 1U; }

  protected:
    void syncRuntimeStateTo(BaseEffect& target) const
    {
        target.renderedFrames_ = renderedFrames_;
        target.lastRenderSequence_ = lastRenderSequence_;
        target.initialized_ = initialized_;
    }

    virtual void onBegin(PixelView&, RuntimePaletteInterface&) {}

    virtual void renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
                              const EffectTimingContext& timingContext) = 0;

    uint32_t renderedFrames_ = 0;
    uint32_t lastRenderSequence_ = 0;
    bool initialized_ = false;
};

using BaseEffectPtr = std::unique_ptr<BaseEffect>;

} // namespace PicoLED::Render