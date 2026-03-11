#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "colors/Color.h"
#include "colors/palette/Palette.h"
#include "colors/palette/Sampling.h"
#include "config/PaletteConfig.h"

namespace PicoLED
{

using PaletteRuntimeColor = lw::Rgbcw16Color;
using RuntimePalette = lw::colors::palettes::Palette<PaletteRuntimeColor>;
using RuntimePaletteInterface = lw::colors::palettes::IPalette<PaletteRuntimeColor>;
using RuntimePaletteHandle = std::unique_ptr<RuntimePaletteInterface>;
using lw::colors::palettes::samplePalette;

struct GradientStop
{
    uint8_t position = 0;
    PaletteRuntimeColor color{};

    bool operator==(const GradientStop&) const = default;
};

struct ResolvedPalette
{
    std::string id;
    std::string displayName;
    double sortOrder = 0.0;
    PaletteSourceKind sourceKind = PaletteSourceKind::Stops;
    std::string sourceId;
    std::vector<GradientStop> stops;
};

} // namespace PicoLED