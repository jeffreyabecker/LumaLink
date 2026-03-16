#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/ConfigurationManager.h"

namespace PicoLED
{

class PresetValueStore
{
  public:
    static constexpr std::size_t MaxKeyLength = 200;
    static constexpr std::size_t MaxValueBytes = 4096;

    explicit PresetValueStore(ConfigurationManager& configurationManager);

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] uint32_t stateVersion() const;
    [[nodiscard]] std::vector<std::string> keys() const;
    [[nodiscard]] std::optional<std::string> getValueJson(std::string_view key) const;
    [[nodiscard]] bool setValueJson(std::string_view key, std::string_view valueJson);
    [[nodiscard]] bool removeValue(std::string_view key);

    [[nodiscard]] static std::optional<std::string> validateKey(std::string_view key);

  private:
    struct StoredValueEnvelope
    {
        uint32_t schemaVersion = 1;
        std::string key;
        std::string value;
    };

    static constexpr std::string_view StoreRoot = "preset-store";

    [[nodiscard]] static bool isAllowedSegmentCharacter(char character);
    [[nodiscard]] static std::string documentKeyFor(std::string_view key);
    [[nodiscard]] static std::optional<StoredValueEnvelope> parseStoredValueEnvelope(const ConfigDocument& document);
    [[nodiscard]] static std::vector<uint8_t> serializeStoredValueEnvelope(const StoredValueEnvelope& envelope);

    ConfigurationManager& configurationManager_;
    bool initialized_ = false;
    uint32_t stateVersion_ = 0;
};

} // namespace PicoLED