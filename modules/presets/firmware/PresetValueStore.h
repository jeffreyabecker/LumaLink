#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <LumaLinkJson.h>

#include "kernel/ConfigurationManager.h"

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

class PresetValueStore
{
  public:
    static constexpr std::size_t MaxKeyLength = LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH;
    static constexpr std::size_t MaxValueBytes = LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES;

    explicit PresetValueStore(ConfigurationManager& configManager);

    bool begin();
     bool ready() const;
     uint32_t stateVersion() const;
     std::vector<std::string> keys(std::string_view startsWith = {}) const;
     std::optional<std::vector<uint8_t>> getValue(std::string_view key) const;
     bool setValue(std::string_view key, const std::vector<uint8_t>& value);
     bool removeValue(std::string_view key);

     static std::optional<std::string> validateKey(std::string_view key);

  private:
    static constexpr std::string_view StoreRoot = LUMALINK_PRESET_VALUE_STORE_ROOT;

     static bool isAllowedSegmentCharacter(char character);

    ConfigurationManager* configManager_ = nullptr;
    bool initialized_ = false;
    uint32_t stateVersion_ = 0;
};

using PresetKeysSpec = lumalink::json::spec::array_of<lumalink::json::spec::string<>>;
using PresetValueSpec = lumalink::json::spec::string<>;
using PresetKeySpec = lumalink::json::spec::string<>;

} // namespace lumalink