#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <LumaLinkJson.h>

#include "ConfigurationManager.h"

#ifndef LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH
#define LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH 200
#endif

#ifndef LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES
#define LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES 4096
#endif

#ifndef LUMALINK_PRESET_VALUE_STORE_ROOT
#define LUMALINK_PRESET_VALUE_STORE_ROOT "preset-store"
#endif

namespace lumalink
{

inline bool isValidPresetKeyPattern(const std::string_view key)
{
    if (key.empty() || key.size() > LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH)
    {
        return false;
    }

    if (key.front() == '/' || key.front() == '\\' || key.back() == '/' || key.back() == '\\')
    {
        return false;
    }

    std::size_t segmentStart = 0;
    while (segmentStart < key.size())
    {
        const std::size_t separatorIndex = key.find('/', segmentStart);
        const std::size_t segmentEnd = separatorIndex == std::string_view::npos ? key.size() : separatorIndex;
        const std::string_view segment = key.substr(segmentStart, segmentEnd - segmentStart);

        if (segment.empty() || segment == "." || segment == "..")
        {
            return false;
        }

        for (const char character : segment)
        {
            const bool isAlpha = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
            const bool isDigit = character >= '0' && character <= '9';
            if (!isAlpha && !isDigit && character != '.' && character != '_' && character != '-')
            {
                return false;
            }
        }

        if (separatorIndex == std::string_view::npos)
        {
            break;
        }

        segmentStart = separatorIndex + 1;
    }

    return true;
}

class PresetValueStore
{
  public:
    static constexpr std::size_t MaxKeyLength = LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH;
    static constexpr std::size_t MaxValueBytes = LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES;

    explicit PresetValueStore(ConfigurationManager& configManager);

    std::vector<std::string> keys(std::string_view startsWith = {}) const;
    std::optional<std::vector<uint8_t>> getValue(std::string_view key) const;
    bool setValue(std::string_view key, const std::vector<uint8_t>& value);
    bool removeValue(std::string_view key);

  private:
    static constexpr std::string_view StoreRoot = LUMALINK_PRESET_VALUE_STORE_ROOT;

    ConfigurationManager* configManager_ = nullptr;
};

using PresetKeySpec = lumalink::json::spec::string<
    lumalink::json::opts::not_empty<"preset key is required">,
    lumalink::json::opts::pattern<isValidPresetKeyPattern,
                                  "^[A-Za-z0-9._-]+(?:/[A-Za-z0-9._-]+)*$",
                                  "preset key must use slash-delimited path segments">>;
using PresetKeysSpec = lumalink::json::spec::array_of<PresetKeySpec>;
using PresetValueSpec = lumalink::json::spec::string<>;

} // namespace lumalink