#pragma once
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"
namespace PicoLED::Render::EffectsHelper
{
class PixelViewSampler
{
  public:
    PixelViewSampler(PixelView& pixels) : pixels_(pixels) {}

    [[nodiscard]] Color operator()(const size_t index) const { return pixels_[index]; }

  private:
    PixelView& pixels_;
};
} // namespace PicoLED::Render::EffectsHelper