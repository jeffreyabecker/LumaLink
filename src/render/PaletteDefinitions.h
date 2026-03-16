#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "kernel/EffectRegistration.h"

namespace PicoLED
{

[[nodiscard]] inline bool paletteSourceLooksLikeStops(const std::string_view source)
{
    return source.find(',') != std::string_view::npos || source.find('|') != std::string_view::npos;
}

struct PaletteCatalogEntry
{
    std::string id;
    std::string displayName;
    std::vector<Render::EffectParameterDescriptor> parameters{};

    [[nodiscard]] bool operator==(const PaletteCatalogEntry& other) const = default;
};

} // namespace PicoLED