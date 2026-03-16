#pragma once

#include <cstdint>
#include <vector>

#include "control/contracts/palette/readmodels/PaletteCatalogEntryReadModel.h"

namespace PicoLED
{

namespace PaletteControl
{

struct PaletteCatalogReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<PaletteCatalogEntryReadModel> palettes;
};

} // namespace PaletteControl

} // namespace PicoLED