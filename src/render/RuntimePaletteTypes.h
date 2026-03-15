#pragma once

#include <memory>

#include "ColorTypes.h"
#include "colors/palette/Types.h"

namespace PicoLED
{

using RuntimePaletteInterface = ::lw::colors::palettes::IPalette<Color>;
using RuntimePaletteHandle = std::unique_ptr<RuntimePaletteInterface>;

} // namespace PicoLED