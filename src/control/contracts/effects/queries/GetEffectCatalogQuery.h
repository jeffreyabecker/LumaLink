#pragma once

#include <string_view>

namespace PicoLED
{

namespace EffectControl
{

struct GetEffectCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.effect.catalog";
};

} // namespace EffectControl

} // namespace PicoLED