#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "kernel/EffectRegistration.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink
{

[[nodiscard]] inline bool paletteSourceLooksLikeStops(const std::string_view source)
{
    return source.find(',') != std::string_view::npos || source.find('|') != std::string_view::npos;
}

[[nodiscard]] inline std::string makeFullRangeStopPaletteSource(const std::string_view startColorHex,
                                                                const std::string_view endColorHex)
{
    return "0," + std::string(startColorHex) + "|" +
           std::to_string(static_cast<unsigned long long>(PaletteDomainMaxIndex)) + "," + std::string(endColorHex);
}

struct PaletteCatalogEntry
{
    std::string id;
    std::string displayName;
    std::vector<render::EffectParameterDescriptor> parameters{};

    [[nodiscard]] bool operator==(const PaletteCatalogEntry& other) const = default;
};

} // namespace lumalink