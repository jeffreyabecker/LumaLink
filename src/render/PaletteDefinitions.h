#pragma once

#include <ArduinoJson.h>

#include <string>
#include <string_view>
#include <vector>

#include "kernel/EffectRegistration.h"
#include "util/Json.h"

namespace PicoLED
{

[[nodiscard]] inline bool paletteSourceLooksLikeStops(const std::string_view source)
{
    return source.find(',') != std::string_view::npos || source.find('|') != std::string_view::npos;
}

[[nodiscard]] inline std::string paletteSourceFromJsonValue(const JsonVariantConst& json)
{
    if (json.is<const char*>())
    {
        return json.as<const char*>();
    }

    if (json.is<JsonObjectConst>())
    {
        const JsonObjectConst object = json.as<JsonObjectConst>();
        if (!object["stops"].isNull())
        {
            return object["stops"] | "";
        }

        if (!object["paletteId"].isNull())
        {
            return object["paletteId"] | "";
        }
    }

    return {};
}

struct PaletteCatalogEntry
{
    std::string id;
    std::string displayName;
    std::vector<Render::EffectParameterDescriptor> parameters{};

    [[nodiscard]] bool operator==(const PaletteCatalogEntry& other) const = default;
};

} // namespace PicoLED