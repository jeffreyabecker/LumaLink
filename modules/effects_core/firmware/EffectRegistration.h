#pragma once

#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <type_traits>

#include <LumaLinkJson.h>

#include "render/BaseEffect.h"

namespace lumalink::render
{

using EffectId = std::string;
using EffectInstanceFactory = std::function<BaseEffectPtr()>;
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

inline ParameterValidationResult validateObjectParameters(const JsonVariantConst parameters)
{
    if (parameters.isNull() || parameters.is<JsonObjectConst>())
    {
        return {};
    }

    return std::unexpected(
        lumalink::json::error{.code = lumalink::json::error_code::unexpected_type, .message = "expected object"});
}

inline ParameterValidationCallback makeObjectParameterValidator()
{
    return [](const JsonVariantConst parameters) -> ParameterValidationResult { return validateObjectParameters(parameters); };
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
            !static_cast<bool>(validateParameters) ||
            !static_cast<bool>(factory))
        {
            return false;
        }

        JsonDocument schema = getJsonSchema();
        return schema.as<JsonVariantConst>().is<JsonObjectConst>();
    }

    BaseEffectPtr createInstance() const
    {
        if (!factory)
        {
            return {};
        }

        return factory();
    }
};

} // namespace lumalink::render
