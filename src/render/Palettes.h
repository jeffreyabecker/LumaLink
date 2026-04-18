#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

#include "colors/Color.h"
#include "colors/palette/PaletteDomain.h"
#include "colors/palette/Types.h"
#include "core/PixelView.h"

namespace lw::colors::palettes::detail
{

extern const size_t PaletteDomainMaxIndex;
extern const size_t PaletteDomainSpan;
extern const uint32_t PaletteCanonicalFractionScale;
extern const uint32_t PaletteCanonicalMaxFixed;
extern const uint32_t PaletteCanonicalWrapSpan;

} // namespace lw::colors::palettes::detail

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