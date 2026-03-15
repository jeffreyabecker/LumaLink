#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "config/PaletteConfig.h"

namespace PicoLED
{

namespace PaletteControl
{

[[nodiscard]] inline const char* paletteSourceKindName(const PaletteSourceKind kind)
{
    switch (kind)
    {
        case PaletteSourceKind::Stops:
            return "stops";
        case PaletteSourceKind::Generator:
            return "generator";
    }

    return "stops";
}

[[nodiscard]] inline PaletteSourceKind paletteSourceKindFromString(const std::string_view kind)
{
    if (kind == "generator")
    {
        return PaletteSourceKind::Generator;
    }

    return PaletteSourceKind::Stops;
}

struct PaletteCatalogEntryReadModel
{
    std::string id;
    std::string displayName;
    double sortOrder = 0.0;
    std::string sourceKind = "stops";
    std::string stops;
    std::string generatorId;
    std::map<std::string, std::string> params;
};

struct PaletteGeneratorParameterReadModel
{
    std::string key;
    std::string valueType;
    bool required = false;
    std::string defaultValue;
    std::string minimumValue;
    std::string maximumValue;
};

struct PaletteGeneratorDescriptorReadModel
{
    std::string id;
    std::string displayName;
    std::vector<PaletteGeneratorParameterReadModel> parameters;
};

struct PaletteCatalogReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string fallbackPaletteId;
    std::vector<std::string> supportedGeneratorIds;
    std::vector<PaletteGeneratorDescriptorReadModel> generators;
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

struct UpsertPaletteCommand
{
    static constexpr std::string_view TypeKey = "command.palette.upsert";

    PaletteDefinitionConfig palette;
};

struct RemovePaletteCommand
{
    static constexpr std::string_view TypeKey = "command.palette.remove";

    std::string paletteId;
};

struct ReorderPalettesCommand
{
    static constexpr std::string_view TypeKey = "command.palette.reorder";

    std::vector<std::string> orderedIds;
};

} // namespace PaletteControl

} // namespace PicoLED

#include "control/contracts/palette/PaletteControlJsonCodecs.h"