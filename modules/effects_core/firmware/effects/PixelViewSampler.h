#pragma once

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/PaletteDomainCompat.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink::render::effects_helper
{
class PixelViewSampler
{
  public:
    PixelViewSampler(lw::PixelView<lw::Color>& pixels) : pixels_(pixels) {}

    [[nodiscard]] lw::Color operator()(const size_t index) const { return pixels_[index]; }

  private:
    lw::PixelView<lw::Color>& pixels_;
};
} // namespace lumalink::render::effects_helper