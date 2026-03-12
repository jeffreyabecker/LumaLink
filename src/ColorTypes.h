#pragma once

#include "colors/Color.h"
#include "core/PixelView.h"

namespace PicoLED
{

using Color = lw::Rgbcw16Color;
using PixelView = lw::PixelView<Color>;

} // namespace PicoLED