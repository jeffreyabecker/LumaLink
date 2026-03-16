#include "kernel/PresetValueStore.h"

#include <ArduinoJson.h>

#include <span>
#include <vector>

namespace PicoLED
{

PresetValueStore::PresetValueStore(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

bool PresetValueStore::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!configurationManager_.ready())
    {
        return false;
    }

    initialized_ = true;
    return true;
}

bool PresetValueStore::ready() const
{
    return initialized_;
}

uint32_t PresetValueStore::stateVersion() const
{
    return stateVersion_;
}

std::vector<std::string> PresetValueStore::keys() const
{
    if (!initialized_)
    {
        return {};
    }

    std::vector<std::string> storedKeys;
    for (const std::string& key : configurationManager_.listDocuments(StoreRoot))
    {
        if (getValueJson(key).has_value())
        {
            storedKeys.push_back(key);
        }
    }

    return storedKeys;
}

std::optional<std::string> PresetValueStore::getValueJson(std::string_view key) const
{
    if (!initialized_ || validateKey(key).has_value())
    {
        return std::nullopt;
    }

    const ConfigDocument document = configurationManager_.readDocument(documentKeyFor(key));
    if (!document.exists)
    {
        return std::nullopt;
    }

    const auto envelope = parseStoredValueEnvelope(document);
    if (!envelope.has_value() || envelope->key != key)
    {
        return std::nullopt;
    }

    return envelope->value;
}

bool PresetValueStore::setValueJson(std::string_view key, std::string_view valueJson)
{
    if (!initialized_ || validateKey(key).has_value() || valueJson.size() > MaxValueBytes)
    {
        return false;
    }

    const StoredValueEnvelope envelope{
        .schemaVersion = 1,
        .key = std::string(key),
        .value = std::string(valueJson),
    };

    const std::vector<uint8_t> content = serializeStoredValueEnvelope(envelope);
    if (!configurationManager_.writeDocument(documentKeyFor(key),
                                             std::span<const uint8_t>(content.data(), content.size())))
    {
        return false;
    }

    stateVersion_ += 1;
    return true;
}

bool PresetValueStore::removeValue(std::string_view key)
{
    if (!initialized_ || validateKey(key).has_value())
    {
        return false;
    }

    const bool existed = configurationManager_.readDocument(documentKeyFor(key)).exists;
    if (!configurationManager_.removeDocument(documentKeyFor(key)))
    {
        return false;
    }

    if (existed)
    {
        stateVersion_ += 1;
    }

    return true;
}

std::optional<std::string> PresetValueStore::validateKey(std::string_view key)
{
    if (key.empty())
    {
        return std::string("Preset key must not be empty");
    }

    if (key.size() > MaxKeyLength)
    {
        return std::string("Preset key exceeds the maximum length");
    }

    if (key.front() == '/' || key.front() == '\\' || key.back() == '/' || key.back() == '\\')
    {
        return std::string("Preset key must not begin or end with a path separator");
    }

    std::size_t segmentStart = 0;
    while (segmentStart < key.size())
    {
        const std::size_t separatorIndex = key.find('/', segmentStart);
        const std::size_t segmentEnd = separatorIndex == std::string_view::npos ? key.size() : separatorIndex;
        const std::string_view segment = key.substr(segmentStart, segmentEnd - segmentStart);

        if (segment.empty())
        {
            return std::string("Preset key must not contain empty path segments");
        }

        if (segment == "." || segment == "..")
        {
            return std::string("Preset key must not contain '.' or '..' segments");
        }

        for (const char character : segment)
        {
            if (!isAllowedSegmentCharacter(character))
            {
                return std::string("Preset key contains unsupported characters");
            }
        }

        if (separatorIndex == std::string_view::npos)
        {
            break;
        }

        segmentStart = separatorIndex + 1;
    }

    return std::nullopt;
}

bool PresetValueStore::isAllowedSegmentCharacter(const char character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9') || character == '.' || character == '_' || character == '-';
}

std::string PresetValueStore::documentKeyFor(std::string_view key)
{
    std::string documentKey(StoreRoot);
    documentKey += '/';
    documentKey.append(key.begin(), key.end());
    return documentKey;
}

std::optional<PresetValueStore::StoredValueEnvelope>
PresetValueStore::parseStoredValueEnvelope(const ConfigDocument& document)
{
    if (!document.exists)
    {
        return std::nullopt;
    }

    JsonDocument jsonDocument;
    if (deserializeJson(jsonDocument, document.content.data(), document.content.size()))
    {
        return std::nullopt;
    }

    const JsonObjectConst json = jsonDocument.as<JsonObjectConst>();
    if (json.isNull())
    {
        return std::nullopt;
    }

    if (!json["key"].is<const char*>() || !json["value"].is<const char*>())
    {
        return std::nullopt;
    }

    return StoredValueEnvelope{
        .schemaVersion = json["schemaVersion"] | 1U,
        .key = json["key"] | "",
        .value = json["value"] | "",
    };
}

std::vector<uint8_t> PresetValueStore::serializeStoredValueEnvelope(const StoredValueEnvelope& envelope)
{
    JsonDocument jsonDocument;
    JsonObject json = jsonDocument.to<JsonObject>();
    json["schemaVersion"] = envelope.schemaVersion;
    json["key"] = envelope.key.c_str();
    json["value"] = envelope.value.c_str();

    std::vector<uint8_t> content(measureJson(jsonDocument) + 1, 0U);
    const std::size_t bytesWritten = serializeJson(jsonDocument, content.data(), content.size());
    content.resize(bytesWritten);
    return content;
}

} // namespace PicoLED