#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string_view>

namespace lumalink::render
{

inline JsonDocument makeEmptyJsonObjectDocument()
{
    JsonDocument document;
    document.to<JsonObject>();
    return document;
}

inline JsonDocument cloneJsonDocument(const JsonVariantConst source)
{
    JsonDocument document;
    document.set(source);
    return document;
}

inline JsonDocument cloneJsonObjectDocument(const JsonObjectConst source)
{
    JsonDocument document = makeEmptyJsonObjectDocument();
    document.as<JsonObject>().set(source);
    return document;
}

inline void mergeJsonVariant(JsonVariant destination, JsonVariantConst source);

inline void mergeJsonObject(JsonObject destination, const JsonObjectConst source)
{
    for (const JsonPairConst member : source)
    {
        JsonVariant destinationValue = destination[member.key().c_str()];
        const JsonVariantConst sourceValue = member.value();

        if (sourceValue.is<JsonObjectConst>())
        {
            if (!destinationValue.is<JsonObject>())
            {
                destinationValue.to<JsonObject>();
            }

            mergeJsonObject(destinationValue.as<JsonObject>(), sourceValue.as<JsonObjectConst>());
            continue;
        }

        mergeJsonVariant(destinationValue, sourceValue);
    }
}

inline void mergeJsonVariant(JsonVariant destination, const JsonVariantConst source)
{
    if (source.is<JsonObjectConst>())
    {
        if (!destination.is<JsonObject>())
        {
            destination.to<JsonObject>();
        }

        mergeJsonObject(destination.as<JsonObject>(), source.as<JsonObjectConst>());
        return;
    }

    destination.set(source);
}

inline bool jsonVariantEquals(const JsonVariantConst lhs, const JsonVariantConst rhs)
{
    if (lhs.isNull() || rhs.isNull())
    {
        return lhs.isNull() == rhs.isNull();
    }

    if (lhs.is<JsonObjectConst>() || rhs.is<JsonObjectConst>())
    {
        if (!lhs.is<JsonObjectConst>() || !rhs.is<JsonObjectConst>())
        {
            return false;
        }

        const JsonObjectConst leftObject = lhs.as<JsonObjectConst>();
        const JsonObjectConst rightObject = rhs.as<JsonObjectConst>();
        if (leftObject.size() != rightObject.size())
        {
            return false;
        }

        for (const JsonPairConst member : leftObject)
        {
            const JsonVariantConst rightValue = rightObject[member.key().c_str()];
            if (rightValue.isUnbound())
            {
                return false;
            }

            if (!jsonVariantEquals(member.value(), rightValue))
            {
                return false;
            }
        }

        return true;
    }

    if (lhs.is<JsonArrayConst>() || rhs.is<JsonArrayConst>())
    {
        if (!lhs.is<JsonArrayConst>() || !rhs.is<JsonArrayConst>())
        {
            return false;
        }

        const JsonArrayConst leftArray = lhs.as<JsonArrayConst>();
        const JsonArrayConst rightArray = rhs.as<JsonArrayConst>();
        if (leftArray.size() != rightArray.size())
        {
            return false;
        }

        for (size_t index = 0; index < leftArray.size(); ++index)
        {
            if (!jsonVariantEquals(leftArray[index], rightArray[index]))
            {
                return false;
            }
        }

        return true;
    }

    if (lhs.is<const char*>() || rhs.is<const char*>())
    {
        if (!lhs.is<const char*>() || !rhs.is<const char*>())
        {
            return false;
        }

        return std::string_view(lhs.as<const char*>()) == std::string_view(rhs.as<const char*>());
    }

    if (lhs.is<bool>() || rhs.is<bool>())
    {
        return lhs.is<bool>() && rhs.is<bool>() && lhs.as<bool>() == rhs.as<bool>();
    }

    if (lhs.is<float>() || lhs.is<double>() || rhs.is<float>() || rhs.is<double>())
    {
        return lhs.as<double>() == rhs.as<double>();
    }

    if (lhs.is<int64_t>() && rhs.is<int64_t>())
    {
        return lhs.as<int64_t>() == rhs.as<int64_t>();
    }

    if (lhs.is<uint64_t>() && rhs.is<uint64_t>())
    {
        return lhs.as<uint64_t>() == rhs.as<uint64_t>();
    }

    if (lhs.is<int64_t>() && rhs.is<uint64_t>())
    {
        const int64_t leftValue = lhs.as<int64_t>();
        return leftValue >= 0 && static_cast<uint64_t>(leftValue) == rhs.as<uint64_t>();
    }

    if (lhs.is<uint64_t>() && rhs.is<int64_t>())
    {
        const int64_t rightValue = rhs.as<int64_t>();
        return rightValue >= 0 && lhs.as<uint64_t>() == static_cast<uint64_t>(rightValue);
    }

    return false;
}

inline bool jsonDocumentEquals(const JsonDocument& lhs, const JsonDocument& rhs)
{
    return jsonVariantEquals(lhs.as<JsonVariantConst>(), rhs.as<JsonVariantConst>());
}

} // namespace lumalink::render