#pragma once

#include <cstdint>

#include "control/contracts/palette/readmodels/PaletteCatalogEntryReadModel.h"

namespace PicoLED
{

namespace PaletteControl
{

struct PaletteReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    PaletteCatalogEntryReadModel palette;
};

} // namespace PaletteControl

} // namespace PicoLED