#pragma once

#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <type_traits>

#include <LumaLinkJson.h>

#include "IdSpec.h"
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

    BaseEffectPtr createInstance() const
    {
        if (!factory)
        {
            return {};
        }

        return factory();
    }
};

using EffectRegistrationSchemaSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::IdSpec>,
                                 lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"sourceModule", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"tags", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"parameters", lumalink::json::spec::any<>>>;

class EffectRegistrationCodec
{
  public:
    template <typename InnerSpec, typename T>
    static lumalink::json::expected<T> decode(const JsonVariantConst, const lumalink::json::decode_state& state)
    {
        static_assert(std::is_same_v<T, EffectRegistration>,
                      "EffectRegistrationCodec only supports EffectRegistration");

        return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
            lumalink::json::error_code::validation_failed, state.context,
            "effect registrations are runtime-only and cannot be deserialized"));
    }

    template <typename InnerSpec, typename T>
    static lumalink::json::expected_void encode(const T& value, JsonVariant destination,
                                                const lumalink::json::encode_state& state)
    {
        static_assert(std::is_same_v<T, EffectRegistration>,
                      "EffectRegistrationCodec only supports EffectRegistration");

        if (value.id.empty())
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context, "effect id is required"));
        }

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        object["id"] = value.id;
        object["displayName"] = value.displayName;
        object["sourceModule"] = value.sourceModule;
        object["description"] = value.description;
        object["tags"] = value.tags;

        const JsonDocument parameterSchemaDocument = value.getJsonSchema ? value.getJsonSchema() : JsonDocument{};
        const JsonVariantConst parameterSchema = parameterSchemaDocument.as<JsonVariantConst>();
        if (parameterSchema.isNull())
        {
            object["parameters"] = JsonObject();
        }
        else if (!parameterSchema.is<JsonObjectConst>())
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context,
                "effect parameter schema must be an object"));
        }
        else
        {
            object["parameters"].set(parameterSchema);
        }

        return {};
    }

    template <typename InnerSpec> static lumalink::json::expected_void emit_schema(JsonVariant destination)
    {
        auto result = lumalink::json::generate_schema<InnerSpec>(destination);
        if (!result.has_value())
        {
            return result;
        }

        JsonObject schema = destination.to<JsonObject>();
        JsonObject properties = schema["properties"].to<JsonObject>();
        JsonObject parameterSchema = properties["parameters"].to<JsonObject>();
        parameterSchema["type"] = "object";
        parameterSchema["description"] = "JSON Schema document describing the effect parameter object.";
        return {};
    }
};

using EffectRegistrationSpec = lumalink::json::spec::with_codec<EffectRegistrationSchemaSpec, EffectRegistrationCodec>;
using EffectCatalogSpec = lumalink::json::spec::array_of<EffectRegistrationSpec>;

} // namespace lumalink::render
