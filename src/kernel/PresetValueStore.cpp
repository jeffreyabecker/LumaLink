#include "kernel/PresetValueStore.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace lumalink
{
PresetValueStore::PresetValueStore(ConfigurationManager& configManager) : configManager_(&configManager)
{
}

bool PresetValueStore::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (configManager_ == nullptr)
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

std::vector<std::string> PresetValueStore::keys(const std::string_view startsWith) const
{
    if (!initialized_)
    {
        return {};
    }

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

std::optional<std::string> PresetValueStore::getValue(std::string_view key) const
{
    if (!initialized_ || validateKey(key).has_value())
    {
        return std::nullopt;
    }

    if (configManager_ == nullptr)
    {
        return std::nullopt;
    }

    ConfigDocument document = configManager_->readDocument(documentPathFor(key));
    if (!document.exists)
    {
        return std::nullopt;
    }

    return std::string(document.content.begin(), document.content.end());
}

bool PresetValueStore::setValue(std::string_view key, std::string_view value)
{
    if (!initialized_ || validateKey(key).has_value() || value.size() > MaxValueBytes)
    {
        return false;
    }

    if (configManager_ == nullptr)
    {
        return false;
    }

    const std::vector<uint8_t> content(value.begin(), value.end());
    if (!configManager_->writeDocument(documentPathFor(key), content))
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

    if (configManager_ == nullptr)
    {
        return false;
    }

    const bool existed = getValue(key).has_value();
    if (existed && !configManager_->removeDocument(documentPathFor(key)))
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

std::string PresetValueStore::documentPathFor(std::string_view key)
{
    return documentPathFor(StoreRoot, key);
}

std::string PresetValueStore::documentPathFor(std::string_view rootPath, std::string_view key)
{
    std::string documentKey(StoreRoot);
    if (!rootPath.empty())
    {
        documentKey.assign(rootPath.begin(), rootPath.end());
    }

    if (!key.empty())
    {
        if (!documentKey.empty() && documentKey.back() != '/')
        {
            documentKey += '/';
        }

        documentKey.append(key.begin(), key.end());
    }

    return documentKey;
}

} // namespace lumalink