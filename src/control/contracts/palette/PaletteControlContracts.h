#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/EffectRegistration.h"

namespace PicoLED
{

namespace PaletteControl
{

struct PaletteCatalogEntryReadModel
{
    std::string id;
    std::string displayName;
    std::vector<Render::EffectParameterDescriptor> parameters;
};

struct PaletteCatalogReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<PaletteCatalogEntryReadModel> palettes;
};

struct PaletteReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    PaletteCatalogEntryReadModel palette;
};

struct GetPaletteCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.palette.catalog";
};

struct GetPaletteQuery
{
    static constexpr std::string_view TypeKey = "query.palette.get";

    std::string paletteId;
};

} // namespace PaletteControl

} // namespace PicoLED

#include "control/contracts/palette/PaletteControlJsonCodecs.h"