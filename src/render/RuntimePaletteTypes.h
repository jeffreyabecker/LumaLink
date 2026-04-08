#pragma once

#include <cstddef>
#include <functional>
#include <memory>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Types.h"
#include "colors/palette/PaletteDomain.h"

namespace lumalink
{

using RuntimePaletteInterface = ::lw::colors::palettes::IPalette<lw::Color>;
using RuntimePalette = ::lw::colors::palettes::Palette<lw::Color>;
using RuntimePaletteHandle = std::unique_ptr<RuntimePaletteInterface>;
using RuntimePaletteFactory = std::function<RuntimePaletteHandle()>;

#ifndef LW_PALETTE_DOMAIN_MAX_INDEX
#define LW_PALETTE_DOMAIN_MAX_INDEX 255u
#endif

using RuntimePaletteIndex = size_t;

inline constexpr RuntimePaletteIndex PaletteDomainMaxIndex =
    static_cast<RuntimePaletteIndex>(LW_PALETTE_DOMAIN_MAX_INDEX);

} // namespace lumalink