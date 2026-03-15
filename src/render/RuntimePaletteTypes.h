#pragma once

#include <functional>
#include <memory>

#include "ColorTypes.h"
#include "colors/palette/Types.h"

namespace PicoLED
{

using RuntimePaletteInterface = ::lw::colors::palettes::IPalette<Color>;
using RuntimePalette = ::lw::colors::palettes::Palette<Color>;
using RuntimePaletteHandle = std::unique_ptr<RuntimePaletteInterface>;
using RuntimePaletteFactory = std::function<RuntimePaletteHandle()>;

} // namespace PicoLED