#pragma once

#include <cstdint>

#include "colors/palette/Sampling.h"
#include "kernel/PaletteRuntime.h"
#include "render/BaseEffect.h"

namespace PicoLED::Render
{

class DefaultEffect : public BaseEffect
{
  public:
    explicit DefaultEffect(const uint32_t frameIntervalMs = 16) : BaseEffect(BaseEffectConfiguration{frameIntervalMs})
    {
    }

  protected:
    void renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t) override
    {
        palette.update(1);
        (void)PicoLED::samplePalette(palette, 0, pixels);
    }
};

} // namespace PicoLED::Render