#include "modules/presets/firmware/PresetValueStore.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace lumalink
{

namespace
{

std::string presetDocumentKey(const std::string_view key)
{
    std::string documentKey(LUMALINK_PRESET_VALUE_STORE_ROOT);
    documentKey += '/';
    documentKey.append(key.begin(), key.end());
    return documentKey;
}

lumalink::json::expected_void validatePresetKeySpec(const std::string_view key)
{
    JsonDocument document;
    return lumalink::json::serialize<lumalink::PresetKeySpec>(std::string(key), document);
}

} // namespace

PresetValueStore::PresetValueStore(ConfigurationManager& configManager) : configManager_(&configManager)
{
}

std::vector<std::string> PresetValueStore::keys(const std::string_view startsWith) const
{
    std::vector<std::string> storedKeys;
    if (configManager_ == nullptr)
    {
        return storedKeys;
    }

    storedKeys = configManager_->listDocuments(StoreRoot);

    for (auto iterator = storedKeys.begin(); iterator != storedKeys.end();)
    {
        if ((!startsWith.empty() && !std::string_view(*iterator).starts_with(startsWith)) ||
            !getValue(*iterator).has_value())
        {
            iterator = storedKeys.erase(iterator);
            continue;
        }

        ++iterator;
    }

    return storedKeys;
}

std::optional<std::vector<uint8_t>> PresetValueStore::getValue(std::string_view key) const
{
    if (!validatePresetKeySpec(key).has_value())
    {
        return std::nullopt;
    }

    if (configManager_ == nullptr)
    {
        return std::nullopt;
    }

    std::optional<std::vector<uint8_t>> document = configManager_->readDocument(presetDocumentKey(key));
    if (!document.has_value())
    {
        return std::nullopt;
    }

    return *document;
}

bool PresetValueStore::setValue(std::string_view key, const std::vector<uint8_t>& value)
{
    if (!validatePresetKeySpec(key).has_value() || value.size() > MaxValueBytes)
    {
        return false;
    }

    if (configManager_ == nullptr)
    {
        return false;
    }

    if (!configManager_->writeDocument(presetDocumentKey(key), value))
    {
        return false;
    }

    return true;
}

bool PresetValueStore::removeValue(std::string_view key)
{
    if (!validatePresetKeySpec(key).has_value())
    {
        return false;
    }

    if (configManager_ == nullptr)
    {
        return false;
    }

    const bool existed = getValue(key).has_value();
    if (existed && !configManager_->removeDocument(presetDocumentKey(key)))
    {
        return false;
    }

    return true;
}
} // namespace lumalink