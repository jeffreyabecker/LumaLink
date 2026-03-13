#pragma once

#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "ColorTypes.h"
#include "colors/palette/Palette.h"
#include "colors/palette/Sampling.h"
#include "config/PaletteConfig.h"

namespace PicoLED
{

using RuntimePalette = lw::colors::palettes::Palette<Color>;
using lw::colors::palettes::samplePalette;

[[nodiscard]] RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteSourceConfig& source);
[[nodiscard]] RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteDefinitionConfig& definition);

} // namespace PicoLED