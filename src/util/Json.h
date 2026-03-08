#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <concepts>
#include <utility>

namespace PicoLED
{

    // Contract: T::fromJsonObject(...) is expected to handle null/missing fields
    // and return an instance populated with sensible default values.
    template <typename T>
    concept IsJsonSerializable = requires(const JsonObject json, T &instance)
    {
        { T::fromJsonObject(json) } -> std::same_as<T>;
        { instance.toJsonObject() } -> std::same_as<JsonObject>;
    };

    template <IsJsonSerializable T>
    [[nodiscard]] T fromJsonObject(const JsonObject &json)
    {
        // Contract: T::fromJsonObject(...) is expected to handle null/missing fields
        // and return an instance populated with sensible default values.
        return T::fromJsonObject(json);
    }

    template <IsJsonSerializable T>
    [[nodiscard]] T fromJsonDocument(const JsonDocument &doc)
    {
        return fromJsonObject<T>(doc.as<JsonObject>());
    }

    template <IsJsonSerializable T>
    [[nodiscard]] JsonObject toJsonObject(const T &instance)
    {
        return instance.toJsonObject();
    }

    template <IsJsonSerializable T>
    [[nodiscard]] JsonDocument toJsonDocument(const T &instance)
    {
        JsonDocument doc;
        doc.set(toJsonObject(instance));
        return doc;
    }

} // namespace PicoLED
