#pragma once

#include <ArduinoJson.h>

#include <concepts>
#include <functional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace PicoLED
{

// Contract: T::fromJsonObject(...) is expected to handle null/missing fields
// and return an instance populated with sensible default values.
template <typename T>
concept IsJsonSerializable = requires(const JsonObject json, T& instance) {
    { T::fromJsonObject(json) } -> std::same_as<T>;
    { instance.toJsonObject() } -> std::same_as<JsonObject>;
};

template <typename T>
concept HasJsonSchema = requires {
    { T::JsonSchema } -> std::convertible_to<std::string_view>;
};

template <typename T>
concept HasSchemaVersionField = requires(T& instance) {
    { instance.schemaVersion } -> std::convertible_to<uint32_t>;
};

template <typename T>
concept HasStateVersionField = requires(T& instance) {
    { instance.stateVersion } -> std::convertible_to<uint32_t>;
};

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
concept IsJsonSchemaSerializable = IsJsonSerializable<T> && HasJsonSchema<T>;

template <typename T>
concept IsReadModelContract = IsJsonSchemaSerializable<T> && HasSchemaVersionField<T> && HasStateVersionField<T>;

template <typename TResponse>
concept IsQueryResponseContract = IsReadModelContract<UnwrapReferenceWrapperT<TResponse>>;

template <HasJsonSchema T> [[nodiscard]] constexpr std::string_view jsonSchema()
{
    return std::string_view(T::JsonSchema);
}

template <IsJsonSerializable T> [[nodiscard]] T fromJsonObject(const JsonObject& json)
{
    // Contract: T::fromJsonObject(...) is expected to handle null/missing fields
    // and return an instance populated with sensible default values.
    return T::fromJsonObject(json);
}

template <IsJsonSerializable T> [[nodiscard]] T fromJsonDocument(const JsonDocument& doc)
{
    return fromJsonObject<T>(doc.as<JsonObject>());
}

template <IsJsonSerializable T> [[nodiscard]] JsonObject toJsonObject(const T& instance)
{
    return instance.toJsonObject();
}

template <IsJsonSerializable T> [[nodiscard]] JsonDocument toJsonDocument(const T& instance)
{
    JsonDocument doc;
    doc.set(toJsonObject(instance));
    return doc;
}

template <typename TValue> void writeOptional(JsonObject& json, const char* key, const std::optional<TValue>& value)
{
    if (value.has_value())
    {
        json[key] = *value;
    }
}

} // namespace PicoLED
