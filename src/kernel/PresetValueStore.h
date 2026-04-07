#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <LumaLinkPlatform.h>

#ifndef LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH
#define LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH 200
#endif

#ifndef LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES
#define LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES 4096
#endif

#ifndef LUMALINK_PRESET_VALUE_STORE_ROOT
#define LUMALINK_PRESET_VALUE_STORE_ROOT "preset-store"
#endif

namespace LumaLink
{

class PresetValueStore
{
  public:
    static constexpr std::size_t MaxKeyLength = LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH;
    static constexpr std::size_t MaxValueBytes = LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES;

    explicit PresetValueStore(lumalink::platform::filesystem::IFileSystem& filesystem);

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] uint32_t stateVersion() const;
    [[nodiscard]] std::vector<std::string> keys(std::string_view startsWith = {}) const;
    [[nodiscard]] std::optional<std::string> getValue(std::string_view key) const;
    [[nodiscard]] bool setValue(std::string_view key, std::string_view value);
    [[nodiscard]] bool removeValue(std::string_view key);

    [[nodiscard]] static std::optional<std::string> validateKey(std::string_view key);

  private:
    static constexpr std::string_view StoreRoot = LUMALINK_PRESET_VALUE_STORE_ROOT;

    [[nodiscard]] static bool isAllowedSegmentCharacter(char character);
    [[nodiscard]] static std::string normalizePath(std::string_view path);
    [[nodiscard]] static std::string relativeListedPath(std::string_view rootPath, std::string_view entryPath);
    [[nodiscard]] static std::string documentPathFor(std::string_view key);
    [[nodiscard]] static std::string documentPathFor(std::string_view rootPath, std::string_view key);
    [[nodiscard]] bool ensureStoreDirectory() const;
    [[nodiscard]] bool ensureParentDirectory(std::string_view filePath) const;

    lumalink::platform::filesystem::IFileSystem& filesystem_;
    bool initialized_ = false;
    uint32_t stateVersion_ = 0;
};

} // namespace LumaLink