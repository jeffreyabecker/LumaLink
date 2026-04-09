#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <LumaLinkJson.h>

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

using PaletteCatalogEntrySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<render::EffectParameterDescriptorSpec>>>;
using PaletteCatalogSpec = lumalink::json::spec::array_of<PaletteCatalogEntrySpec>;

} // namespace lumalink

template <> struct lumalink::json::traits::object_fields<lumalink::PaletteCatalogEntry>
{
    static constexpr auto members =
        std::make_tuple(&lumalink::PaletteCatalogEntry::id, &lumalink::PaletteCatalogEntry::displayName,
                        &lumalink::PaletteCatalogEntry::parameters);
};