#pragma once

#include <ArduinoJson.h>

#include <concepts>
#include <functional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace lumalink
{

template <typename T> struct JsonContractTraits;

struct JsonValidationResult
{
    bool ok = true;
    std::string code;
    std::string message;

    [[nodiscard]] static JsonValidationResult success()
    {
        return JsonValidationResult{
            .ok = true,
            .code = {},
            .message = {},
        };
    }

    [[nodiscard]] static JsonValidationResult failure(std::string code, std::string message)
    {
        return JsonValidationResult{
            .ok = false,
            .code = std::move(code),
            .message = std::move(message),
        };
    }
};

// Contract: T::fromJsonObject(...) is expected to handle null/missing fields
// and return an instance populated with sensible default values.
template <typename T>
concept HasMemberJsonDecodable = requires(const JsonObjectConst json) {
    { T::fromJsonObject(json) } -> std::same_as<T>;
} || requires(const JsonObject json) {
    { T::fromJsonObject(json) } -> std::same_as<T>;
};

template <typename T>
concept HasMemberJsonEncodable = requires(const T& instance) {
    { instance.toJsonObject() } -> std::same_as<JsonObject>;
};

template <typename T>
concept HasMemberJsonValidation = requires(const JsonObjectConst json) {
    { T::validateJsonObject(json) } -> std::same_as<JsonValidationResult>;
};

template <typename T>
concept HasJsonContractTraitsDecodable = requires(const JsonObjectConst json) {
    { JsonContractTraits<T>::fromJsonObject(json) } -> std::same_as<T>;
};

template <typename T>
concept HasJsonContractTraitsEncodable = requires(const T& instance) {
    { JsonContractTraits<T>::toJsonDocument(instance) } -> std::same_as<JsonDocument>;
};

template <typename T>
concept HasJsonContractTraitsValidation = requires(const JsonObjectConst json) {
    { JsonContractTraits<T>::validateJsonObject(json) } -> std::same_as<JsonValidationResult>;
};

template <typename T>
concept IsJsonDecodable = HasMemberJsonDecodable<T> || HasJsonContractTraitsDecodable<T>;

template <typename T>
concept IsJsonEncodable = HasMemberJsonEncodable<T> || HasJsonContractTraitsEncodable<T>;

template <typename T>
concept IsJsonSerializable = IsJsonDecodable<T> && IsJsonEncodable<T>;

template <typename T>
concept HasMemberJsonSchema = requires {
    { T::JsonSchema } -> std::convertible_to<std::string_view>;
};

template <typename T>
concept HasJsonContractTraitsSchema = requires {
    { JsonContractTraits<T>::JsonSchema } -> std::convertible_to<std::string_view>;
};

template <typename T>
concept HasJsonSchema = HasMemberJsonSchema<T> || HasJsonContractTraitsSchema<T>;

template <typename T> struct UnwrapReferenceWrapper
{
    using type = std::remove_cvref_t<T>;
};

template <typename T> struct UnwrapReferenceWrapper<std::reference_wrapper<T>>
{
    using type = std::remove_cvref_t<T>;
};

template <typename T> using UnwrapReferenceWrapperT = typename UnwrapReferenceWrapper<std::remove_cvref_t<T>>::type;

template <typename T>
concept IsJsonSchemaDecodable = IsJsonDecodable<T> && HasJsonSchema<T>;

template <typename T>
concept IsJsonSchemaSerializable = IsJsonSerializable<T> && HasJsonSchema<T>;

template <typename T> concept IsReadModelContract = IsJsonSchemaSerializable<T>;

template <typename TResponse>
concept IsQueryResponseContract = IsReadModelContract<UnwrapReferenceWrapperT<TResponse>>;

template <HasJsonSchema T> [[nodiscard]] constexpr std::string_view jsonSchema()
{
    if constexpr (HasMemberJsonSchema<T>)
    {
        return std::string_view(T::JsonSchema);
    }
    else
    {
        return std::string_view(JsonContractTraits<T>::JsonSchema);
    }
}

template <IsJsonDecodable T> [[nodiscard]] T fromJsonObject(const JsonObjectConst& json)
{
    if constexpr (HasMemberJsonDecodable<T>)
    {
        if constexpr (requires { T::fromJsonObject(json); })
        {
            // Contract: T::fromJsonObject(...) is expected to handle null/missing fields
            // and return an instance populated with sensible default values.
            return T::fromJsonObject(json);
        }
        else
        {
            JsonDocument jsonDocument;
            jsonDocument.set(json);
            return T::fromJsonObject(jsonDocument.as<JsonObject>());
        }
    }
    else
    {
        return JsonContractTraits<T>::fromJsonObject(json);
    }
}

template <IsJsonDecodable T> [[nodiscard]] T fromJsonDocument(const JsonDocument& doc)
{
    return fromJsonObject<T>(doc.as<JsonObjectConst>());
}

template <IsJsonDecodable T> [[nodiscard]] JsonValidationResult validateJsonObject(const JsonObjectConst& json)
{
    if constexpr (HasMemberJsonValidation<T>)
    {
        return T::validateJsonObject(json);
    }

    if constexpr (HasJsonContractTraitsValidation<T>)
    {
        return JsonContractTraits<T>::validateJsonObject(json);
    }

    return JsonValidationResult::success();
}

template <HasMemberJsonEncodable T> [[nodiscard]] JsonObject toJsonObject(const T& instance)
{
    return instance.toJsonObject();
}

template <IsJsonEncodable T> [[nodiscard]] JsonDocument toJsonDocument(const T& instance)
{
    if constexpr (HasMemberJsonEncodable<T>)
    {
        JsonDocument doc;
        doc.set(toJsonObject(instance));
        return doc;
    }
    else
    {
        return JsonContractTraits<T>::toJsonDocument(instance);
    }
}

template <typename TValue> void writeOptional(JsonObject& json, const char* key, const std::optional<TValue>& value)
{
    if (value.has_value())
    {
        json[key] = *value;
    }
}

} // namespace lumalink
