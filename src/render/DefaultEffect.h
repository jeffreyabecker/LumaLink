#pragma once

#include <cstdint>

#include "colors/palette/Sampling.h"
#include "kernel/PaletteManager.h"
#include "render/BaseEffect.h"

namespace PicoLED::Render
{

class DefaultEffect : public BaseEffect
{
  public:
    explicit DefaultEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t) override
    {
        palette.update(1);
        (void)lw::colors::palettes::samplePalette(palette, 0, pixels);
        return defaultFrameDelayMs();
    }
};

} // namespace PicoLED::Render