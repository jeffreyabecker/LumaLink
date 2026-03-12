#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "kernel/PaletteManager.h"
#include "output/OutputFactory.h"

namespace PicoLED::Render
{

using EffectParameterValue = std::variant<int32_t, float, bool, std::string>;

class BaseEffect
{
  public:
    explicit BaseEffect(const uint32_t defaultFrameDelayMs = 33)
        : defaultFrameDelayMs_(sanitizeFrameDelayMs(defaultFrameDelayMs))
    {
    }

    virtual ~BaseEffect() = default;

    virtual void resetRuntimeState()
    {
        renderedFrames_ = 0;
        lastFrameNumber_ = 0;
        initialized_ = false;
    }
    virtual void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) {}

    [[nodiscard]] uint32_t render(PixelView& pixels, RuntimePaletteInterface& palette, const uint32_t frameNumber)
    {
        if (!initialized_)
        {
            initialized_ = true;
            onBegin(pixels, palette);
        }

        const uint32_t nextFrameDelayMs = sanitizeFrameDelayMs(renderEffect(pixels, palette, frameNumber));

        lastFrameNumber_ = frameNumber;
        ++renderedFrames_;
        return nextFrameDelayMs;
    }

  protected:
    [[nodiscard]] uint32_t defaultFrameDelayMs() const { return defaultFrameDelayMs_; }

    virtual void onBegin(PixelView&, RuntimePaletteInterface&) {}

    [[nodiscard]] virtual uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
                                                uint32_t frameNumber) = 0;

    uint32_t defaultFrameDelayMs_ = 33;
    uint32_t renderedFrames_ = 0;
    uint32_t lastFrameNumber_ = 0;
    bool initialized_ = false;

  private:
    [[nodiscard]] static uint32_t sanitizeFrameDelayMs(const uint32_t frameDelayMs)
    {
        return frameDelayMs == 0 ? 1 : frameDelayMs;
    }
};

using BaseEffectPtr = std::unique_ptr<BaseEffect>;

} // namespace PicoLED::Render