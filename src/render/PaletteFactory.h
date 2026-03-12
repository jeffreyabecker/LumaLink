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
using RuntimePaletteInterface = lw::colors::palettes::IPalette<Color>;
using RuntimePaletteHandle = std::unique_ptr<RuntimePaletteInterface>;
using lw::colors::palettes::samplePalette;

[[nodiscard]] std::span<const std::string> supportedGeneratorIds();
[[nodiscard]] RuntimePaletteHandle resolvePalette(std::span<const PaletteDefinitionConfig> palettes,
                                                  std::string_view paletteId);
[[nodiscard]] RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteDefinitionConfig& definition);

} // namespace PicoLED