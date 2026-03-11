#pragma once

#include <cstdint>
#include <memory>
#include <utility>

#include "kernel/PaletteRuntime.h"
#include "output/OutputFactory.h"

namespace PicoLED::Render
{

struct BaseEffectConfiguration
{
    uint32_t frameIntervalMs = 33;
};

struct BaseEffectState
{
    uint32_t renderedFrames = 0;
    uint32_t lastFrameNumber = 0;
    uint32_t currentLogicalLength = 0;
    bool initialized = false;
};

class BaseEffect
{
  public:
    using PixelView = lw::PixelView<OutputSurfaceColor>;

    explicit BaseEffect(BaseEffectConfiguration configuration = {}) : configuration_(std::move(configuration))
    {
        configuration_.frameIntervalMs = sanitizeFrameIntervalMs(configuration_.frameIntervalMs);
    }

    virtual ~BaseEffect() = default;

    [[nodiscard]] uint32_t frameIntervalMs() const { return configuration_.frameIntervalMs; }

    void setFrameIntervalMs(const uint32_t frameIntervalMs)
    {
        configuration_.frameIntervalMs = sanitizeFrameIntervalMs(frameIntervalMs);
    }

    [[nodiscard]] const BaseEffectConfiguration& configuration() const { return configuration_; }

    [[nodiscard]] const BaseEffectState& state() const { return state_; }

    void resetRuntimeState() { state_ = {}; }

    void render(PixelView& pixels, RuntimePaletteInterface& palette, const uint32_t frameNumber)
    {
        const uint32_t logicalLength = static_cast<uint32_t>(pixels.size());
        if (!state_.initialized)
        {
            state_.initialized = true;
            state_.currentLogicalLength = logicalLength;
            onBegin(pixels, palette);
        }
        else if (state_.currentLogicalLength != logicalLength)
        {
            const uint32_t previousLogicalLength = state_.currentLogicalLength;
            state_.currentLogicalLength = logicalLength;
            onPixelsChanged(pixels, palette, previousLogicalLength);
        }

        renderEffect(pixels, palette, frameNumber);

        state_.lastFrameNumber = frameNumber;
        ++state_.renderedFrames;
    }

  protected:
    virtual void onBegin(PixelView&, RuntimePaletteInterface&) {}

    virtual void onPixelsChanged(PixelView&, RuntimePaletteInterface&, uint32_t) {}

    virtual void renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t frameNumber) = 0;

  private:
    [[nodiscard]] static uint32_t sanitizeFrameIntervalMs(const uint32_t frameIntervalMs)
    {
        return frameIntervalMs == 0 ? 1 : frameIntervalMs;
    }

    BaseEffectConfiguration configuration_{};
    BaseEffectState state_{};
};

using BaseEffectPtr = std::unique_ptr<BaseEffect>;

} // namespace PicoLED::Render