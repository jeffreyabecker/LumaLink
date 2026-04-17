#pragma once

#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <LumaLinkJson.h>

#include "colors/palette/PaletteDomain.h"
#include "render/BaseEffect.h"
#include "render/JsonObjectDocument.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink::effects
{

using EffectId = std::string;
using EffectInstanceFactory = std::function<lumalink::render::BaseEffectPtr()>;
using EffectSchemaFactory = std::function<JsonDocument()>;
using ParameterValidationResult = std::expected<void, lumalink::json::error>;
using ParameterValidationCallback = std::function<ParameterValidationResult(JsonVariantConst)>;

enum class EffectStageKind : uint8_t
{
    Source,
    Filter,
};

inline JsonDocument makeEmptyEffectParameterSchema()
{
    JsonDocument schema;
    JsonObject root = schema.to<JsonObject>();
    root["type"] = "object";
    root["additionalProperties"] = false;
    return schema;
}

inline ParameterValidationCallback makeObjectParameterValidator()
{
    return [](const JsonVariantConst parameters) -> ParameterValidationResult
    {
        if (parameters.isNull() || parameters.is<JsonObjectConst>())
        {
            return {};
        }

        return std::unexpected(
            lumalink::json::error{.code = lumalink::json::error_code::unexpected_type, .message = "expected object"});
    };
}

template <typename TValue, typename TSpec, typename TBinding = void>
inline ParameterValidationCallback makeTypedParameterValidator()
{
    return [](const JsonVariantConst parameters) -> ParameterValidationResult
    {
        const auto result = []<typename TResolvedBinding>(const JsonVariantConst source)
        {
            if constexpr (std::is_void_v<TResolvedBinding>)
            {
                return lumalink::json::deserialize<TValue, TSpec>(source);
            }
            else
            {
                return lumalink::json::deserialize<TValue, TSpec, TResolvedBinding>(source);
            }
        }.template operator()<TBinding>(parameters);

        if (!result.has_value())
        {
            return std::unexpected(result.error());
        }

        return {};
    };
}

template <typename TSpec> JsonDocument generateEffectParameterSchemaDocument()
{
    JsonDocument schema;
    const auto result = lumalink::json::generate_schema<TSpec>(schema);
    if (!result.has_value())
    {
        return makeEmptyEffectParameterSchema();
    }

    return schema;
}

struct EffectRegistration
{
    EffectId id{};
    std::string displayName{};
    std::string sourceModule{};
    std::string description{};
    std::string tags{};
    EffectStageKind stageKind = EffectStageKind::Source;
    EffectSchemaFactory getJsonSchema{};
    ParameterValidationCallback validateParameters = makeObjectParameterValidator();
    EffectInstanceFactory factory{};

    bool isValid() const
    {
        if (id.empty() || displayName.empty() || sourceModule.empty() || !static_cast<bool>(getJsonSchema) ||
            !static_cast<bool>(validateParameters) || !static_cast<bool>(factory))
        {
            return false;
        }

        JsonDocument schema = getJsonSchema();
        return schema.as<JsonVariantConst>().is<JsonObjectConst>();
    }

    lumalink::render::BaseEffectPtr createInstance() const
    {
        if (!factory)
        {
            return {};
        }

        return factory();
    }
};

enum class PaletteKind : uint8_t
{
    Generator,
    Stopped,
};

struct HomepagePaletteCurationDocument
{
    uint32_t schemaVersion = 1;
    std::string kind = "palette-homepage-curation";
    std::vector<std::string> paletteIds;

    bool operator==(const HomepagePaletteCurationDocument& other) const = default;
};

struct PaletteRegistration
{
    PaletteKind kind = PaletteKind::Stopped;
    std::string id;
    std::string displayName;
    std::optional<std::string> stops = std::nullopt;
    JsonDocument parameters = makeEmptyEffectParameterSchema();
    ParameterValidationCallback validateParameters = makeObjectParameterValidator();
    RuntimePaletteFactory factory;

    bool operator==(const PaletteRegistration& other) const
    {
        return kind == other.kind && id == other.id && displayName == other.displayName && stops == other.stops &&
               render::jsonDocumentEquals(parameters, other.parameters);
    }
};

inline std::string makeFullRangeStopPaletteSource(const std::string_view startColorHex,
                                                  const std::string_view endColorHex)
{
    return "0," + std::string(startColorHex) + "|" +
           std::to_string(static_cast<unsigned long long>(PaletteDomainMaxIndex)) + "," + std::string(endColorHex);
}

} // namespace lumalink::effects
