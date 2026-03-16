#pragma once

#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

namespace EffectControl
{

struct GetEffectCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.effect.catalog";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return JsonValidationResult::success();
    }

    [[nodiscard]] static GetEffectCatalogQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetEffectCatalogQuery{};
    }
};

} // namespace EffectControl

} // namespace PicoLED