#pragma once

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <LumaLinkJson.h>

#include "LumaLinkConfig.h"
#include "IdSpec.h"
#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/Palettes.h"

namespace lumalink::render
{

struct EffectRenderingContext
{
    uint32_t renderSequence = 0U;
    uint32_t tickIndex = 0U;
    uint32_t tickDelta = 0U;
    uint32_t millisecondsPerTick = RenderTickPeriodMs;
};

class BaseEffect
{
  public:
    virtual ~BaseEffect() = default;

    virtual uint32_t typeCode() const = 0;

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
    virtual void setParameters(JsonVariantConst parameters, EffectRenderingContext& context) {}

    void render(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                const EffectRenderingContext& timingContext)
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

    // Returns the number of ticks to wait before the next eligible render.
    // The default implementation returns the maximum value (render as infrequently as possible).
    // Skip-safe effects override this to return a rate-derived hint for efficiency.
    virtual uint32_t computeScheduleHint(const EffectRenderingContext&) const
    {
        return std::numeric_limits<uint32_t>::max();
    }

  protected:
    void syncRuntimeStateTo(BaseEffect& target) const
    {
        target.renderedFrames_ = renderedFrames_;
        target.lastRenderSequence_ = lastRenderSequence_;
        target.initialized_ = initialized_;
    }

    virtual void onBegin(lw::PixelView<lw::Color>&, RuntimePaletteInterface&) {}

    virtual void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                              const EffectRenderingContext& timingContext) = 0;

    uint32_t renderedFrames_ = 0;
    uint32_t lastRenderSequence_ = 0;
    bool initialized_ = false;
};
class NilEffect : public BaseEffect
{
  public:
    uint32_t typeCode() const override { return 0; }

    uint32_t computeScheduleHint(const EffectRenderingContext&) const override { return 1U; }

  protected:
    void renderEffect(lw::PixelView<lw::Color>&, RuntimePaletteInterface&, const EffectRenderingContext&) override {}
};

using BaseEffectPtr = std::unique_ptr<BaseEffect>;

} // namespace lumalink::render