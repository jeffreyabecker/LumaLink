#pragma once

#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

namespace PaletteControl
{

struct GetPaletteCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.palette.catalog";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return JsonValidationResult::success();
    }

    [[nodiscard]] static GetPaletteCatalogQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetPaletteCatalogQuery{};
    }
};

} // namespace PaletteControl

} // namespace PicoLED