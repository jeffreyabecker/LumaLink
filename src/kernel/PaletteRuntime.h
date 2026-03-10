#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "colors/Color.h"
#include "config/PaletteConfig.h"

namespace PicoLED
{

using PaletteRuntimeColor = lw::colors::Color;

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