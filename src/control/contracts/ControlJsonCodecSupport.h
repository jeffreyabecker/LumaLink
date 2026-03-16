#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "util/Json.h"

namespace PicoLED::ControlJsonCodecSupport
{

template <size_t N> struct StaticSchemaString
{
    std::array<char, N> value{};

    constexpr StaticSchemaString() = default;

    consteval StaticSchemaString(const char (&input)[N])
    {
        for (size_t index = 0; index < N; ++index)
        {
            value[index] = input[index];
        }
    }

    [[nodiscard]] constexpr operator std::string_view() const
    {
        return std::string_view(value.data(), N - 1);
    }
};

template <size_t N> StaticSchemaString(const char (&)[N]) -> StaticSchemaString<N>;

template <size_t NLeft, size_t NRight>
[[nodiscard]] consteval StaticSchemaString<NLeft + NRight - 1> operator+(const StaticSchemaString<NLeft>& left,
                                                                          const StaticSchemaString<NRight>& right)
{
    StaticSchemaString<NLeft + NRight - 1> combined;

    for (size_t index = 0; index < (NLeft - 1); ++index)
    {
        combined.value[index] = left.value[index];
    }

    for (size_t index = 0; index < NRight; ++index)
    {
        combined.value[(NLeft - 1) + index] = right.value[index];
    }

    return combined;
}

[[nodiscard]] inline JsonValidationResult invalidPayload(std::string message)
{
    return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", std::move(message));
}

[[nodiscard]] inline JsonValidationResult requireObjectField(const JsonObjectConst& json, const char* key,
                                                             const char* message)
{
    if (!json[key].is<JsonObjectConst>())
    {
        return invalidPayload(message);
    }

    return JsonValidationResult::success();
}

[[nodiscard]] inline JsonValidationResult requireStringField(const JsonObjectConst& json, const char* key,
                                                             const char* message)
{
    if (!json[key].is<const char*>())
    {
        return invalidPayload(message);
    }

    return JsonValidationResult::success();
}

[[nodiscard]] inline JsonValidationResult requireArrayField(const JsonObjectConst& json, const char* key,
                                                            const char* message)
{
    if (!json[key].is<JsonArrayConst>())
    {
        return invalidPayload(message);
    }

    return JsonValidationResult::success();
}

[[nodiscard]] inline JsonValidationResult requireUint32Field(const JsonObjectConst& json, const char* key,
                                                             const char* message)
{
    if (!(json[key].is<uint32_t>() || json[key].is<uint16_t>() || json[key].is<uint8_t>() || json[key].is<int>()))
    {
        return invalidPayload(message);
    }

    return JsonValidationResult::success();
}

template <typename TQuery> [[nodiscard]] inline TQuery parseEmptyQuery(const JsonObjectConst& json)
{
    (void)json;
    return TQuery{};
}

template <typename TWrapped>
[[nodiscard]] inline TWrapped parseWrappedObject(const JsonObjectConst& json, const char* key)
{
    return PicoLED::fromJsonObject<TWrapped>(json[key].as<JsonObjectConst>());
}

template <typename TItem>
[[nodiscard]] inline std::vector<TItem> parseObjectArray(const JsonObjectConst& json, const char* key)
{
    std::vector<TItem> items;
    JsonArrayConst itemsJson = json[key].as<JsonArrayConst>();
    items.reserve(itemsJson.size());
    for (JsonVariantConst itemValue : itemsJson)
    {
        items.push_back(PicoLED::fromJsonObject<TItem>(itemValue.as<JsonObjectConst>()));
    }

    return items;
}

template <IsJsonEncodable TValue> inline void setSerializedValue(JsonVariant json, const TValue& value)
{
    JsonDocument document = PicoLED::toJsonDocument(value);
    json.set(document.as<JsonVariantConst>());
}

template <IsJsonEncodable TValue> inline void writeWrappedObject(JsonObject& json, const char* key, const TValue& value)
{
    setSerializedValue(json[key], value);
}

template <IsJsonEncodable TValue> inline void appendObjectArrayItem(JsonArray& json, const TValue& value)
{
    JsonVariant itemJson = json.add<JsonVariant>();
    setSerializedValue(itemJson, value);
}

template <IsJsonEncodable TValue>
inline void writeObjectArray(JsonObject& json, const char* key, const std::vector<TValue>& values)
{
    JsonArray valuesJson = json[key].to<JsonArray>();
    for (const TValue& value : values)
    {
        appendObjectArrayItem(valuesJson, value);
    }
}

} // namespace PicoLED::ControlJsonCodecSupport