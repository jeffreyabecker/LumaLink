#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <type_traits>
#include <utility>

namespace PicoLED
{

    template <typename T, typename = void>
    struct IsJsonSerializable : std::false_type
    {
    };
    // Contract: T::fromJsonObject(...) is expected to handle null/missing fields
    // and return an instance populated with sensible default values.
    template <typename T>
    struct IsJsonSerializable<T,
                              std::void_t<decltype(T::fromJsonObject(std::declval<const JsonObject>())),
                                          decltype(std::declval<T &>().toJsonObject())>>
        : std::bool_constant<std::is_same_v<decltype(T::fromJsonObject(std::declval<const JsonObject>())), T> && std::is_same_v<decltype(std::declval<T &>().toJsonObject()), JsonObject>>
    {
    };

    template <typename T, typename = std::enable_if_t<IsJsonSerializable<T>::value>>
    [[nodiscard]] T fromJsonObject(const JsonObject &json)
    {
        // Contract: T::fromJsonObject(...) is expected to handle null/missing fields
        // and return an instance populated with sensible default values.
        return T::fromJsonObject(json);
    }
    template <typename T, typename = std::enable_if_t<IsJsonSerializable<T>::value>>
    [[nodiscard]] T fromJsonDocument(const JsonDocument &doc)
    {
        return fromJsonObject<T>(doc.as<JsonObject>());
    }

    template <typename T, typename = std::enable_if_t<IsJsonSerializable<T>::value>>
    [[nodiscard]] JsonObject toJsonObject(const T &instance)
    {
        return instance.toJsonObject();
    }

    template <typename T, typename = std::enable_if_t<IsJsonSerializable<T>::value>>
    [[nodiscard]] JsonDocument toJsonDocument(const T &instance)
    {
        JsonDocument doc;
        doc.set(toJsonObject(instance));
        return doc;
    }

} // namespace PicoLED
