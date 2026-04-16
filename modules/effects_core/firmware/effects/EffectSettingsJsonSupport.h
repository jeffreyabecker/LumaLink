#pragma once

#include <optional>

#include <LumaLinkJson.h>

#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "render/JsonObjectDocument.h"

namespace lumalink::effect::json_support
{

namespace detail
{

template <typename TPublic, typename TPublicSpec, typename TNormalized, typename TNormalizationSpec>
std::optional<TNormalized> decodeNormalizedEffectSettings(const JsonObjectConst parameters,
                                                          const TPublic& defaultSettings,
                                                          const render::EffectRenderingContext& context)
{
    JsonDocument merged = render::makeEmptyJsonObjectDocument();
    const auto encoded = lumalink::json::serialize<TPublicSpec>(defaultSettings, merged);
    if (!encoded.has_value())
    {
        return std::nullopt;
    }

    render::mergeJsonObject(merged.as<JsonObject>(), parameters);

    const auto decoded = lumalink::json::deserialize<TPublic, TPublicSpec>(merged.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        return std::nullopt;
    }

    return lumalink::effect::normalization::normalize<TNormalized, TNormalizationSpec>(*decoded, context);
}

} // namespace detail

template <typename TPublic, typename TPublicSpec, typename TNormalized, typename TNormalizationSpec>
bool applyNormalizedEffectSettings(TNormalized& destination, const JsonObjectConst parameters,
                                   const TPublic& defaultSettings, const render::EffectRenderingContext& context)
{
    const std::optional<TNormalized> decoded =
        detail::decodeNormalizedEffectSettings<TPublic, TPublicSpec, TNormalized, TNormalizationSpec>(
            parameters, defaultSettings, context);
    if (!decoded.has_value())
    {
        return false;
    }

    destination = *decoded;
    return true;
}

} // namespace lumalink::effect::json_support