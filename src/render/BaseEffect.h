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
    static constexpr uint32_t DefaultFrameDelayMs = 33;

    explicit BaseEffect(const uint32_t defaultFrameDelayMs = DefaultFrameDelayMs)
        : defaultFrameDelayMs_(sanitizeFrameDelayMs(defaultFrameDelayMs))
    {
    }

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

        target.defaultFrameDelayMs_ = defaultFrameDelayMs_;
        syncRuntimeStateTo(target);
    }
    virtual void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) {}

    [[nodiscard]] uint32_t render(PixelView& pixels, RuntimePaletteInterface& palette,
                                  const EffectTimingContext& timingContext)
    {
        if (!initialized_)
        {
            initialized_ = true;
            onBegin(pixels, palette);
        }

        const uint32_t nextFrameDelayMs = sanitizeFrameDelayMs(renderEffect(pixels, palette, timingContext));

        lastRenderSequence_ = timingContext.renderSequence;
        ++renderedFrames_;
        return nextFrameDelayMs;
    }

  protected:
    [[nodiscard]] uint32_t defaultFrameDelayMs() const { return defaultFrameDelayMs_; }

    void syncRuntimeStateTo(BaseEffect& target) const
    {
        target.renderedFrames_ = renderedFrames_;
        target.lastRenderSequence_ = lastRenderSequence_;
        target.initialized_ = initialized_;
    }

    virtual void onBegin(PixelView&, RuntimePaletteInterface&) {}

    [[nodiscard]] virtual uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
                                                const EffectTimingContext& timingContext) = 0;

    uint32_t defaultFrameDelayMs_ = DefaultFrameDelayMs;
    uint32_t renderedFrames_ = 0;
    uint32_t lastRenderSequence_ = 0;
    bool initialized_ = false;

  private:
    [[nodiscard]] static uint32_t sanitizeFrameDelayMs(const uint32_t frameDelayMs)
    {
        return frameDelayMs == 0 ? 1 : frameDelayMs;
    }
};

using BaseEffectPtr = std::unique_ptr<BaseEffect>;

} // namespace PicoLED::Render