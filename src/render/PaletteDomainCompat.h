#pragma once

#include <cstddef>
#include <cstdint>

#ifndef LW_PALETTE_DOMAIN_MAX_INDEX
#define LW_PALETTE_DOMAIN_MAX_INDEX 255u
#endif

namespace lw::colors::palettes::detail
{

extern const size_t PaletteDomainMaxIndex;
extern const size_t PaletteDomainSpan;
extern const uint32_t PaletteCanonicalFractionScale;
extern const uint32_t PaletteCanonicalMaxFixed;
extern const uint32_t PaletteCanonicalWrapSpan;

} // namespace lw::colors::palettes::detail