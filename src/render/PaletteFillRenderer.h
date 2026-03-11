#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "colors/palette/Sampling.h"
#include "kernel/PaletteRuntime.h"
#include "output/OutputManager.h"
#include "render/RenderPipeline.h"

namespace PicoLED::Render
{

class PaletteFillRenderer : public IRenderFrameRenderer
{
  public:
    PaletteFillRenderer(OutputManager& outputManager, std::string_view segmentKey, PaletteManager& paletteManager,
                        std::string_view paletteId, const uint32_t frameIntervalMs = 16)
        : outputManager_(outputManager), segmentKey_(segmentKey), paletteManager_(paletteManager),
          paletteId_(paletteId), frameIntervalMs_(frameIntervalMs)
    {
    }

    [[nodiscard]] uint32_t frameIntervalMs() const override { return frameIntervalMs_; }

    void setSegmentKey(std::string_view segmentKey) { segmentKey_ = std::string(segmentKey); }

    [[nodiscard]] std::string_view segmentKey() const { return segmentKey_; }

    void setPaletteId(std::string_view paletteId)
    {
        paletteId_ = std::string(paletteId);
        palette_ = paletteManager_.resolvePalette(paletteId_);
    }

    [[nodiscard]] std::string_view paletteId() const { return paletteId_; }

    void renderFrame(uint32_t) override
    {
        auto pixels = outputManager_.pixelsForSegment(segmentKey_);
        if (!pixels.has_value())
        {
            return;
        }

        if (!palette_)
        {
            palette_ = paletteManager_.resolvePalette(paletteId_);
        }

        if (!palette_)
        {
            return;
        }

        palette_->update(1);
        (void)PicoLED::samplePalette(*palette_, 0, *pixels);
    }

  private:
    OutputManager& outputManager_;
    std::string segmentKey_{};
    PaletteManager& paletteManager_;
    std::string paletteId_{};
    RuntimePaletteHandle palette_{};
    uint32_t frameIntervalMs_ = 33;
};

} // namespace PicoLED::Render