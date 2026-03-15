#pragma once

#include <ArduinoJson.h>
#include <FS.h>

#include <cstdint>
#include <concepts>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "util/Json.h"

namespace PicoLED
{

struct ConfigDocument
{
    bool exists = false;
    std::vector<uint8_t> content;
};

class ConfigurationManager
{
  public:
    explicit ConfigurationManager(FS& filesystem, const char* configPath);

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] ConfigDocument readDocument(std::string_view documentKey);
    [[nodiscard]] JsonObject read(const char* moduleName);
    bool writeDocument(std::string_view documentKey, std::span<const uint8_t> content);
    bool removeDocument(std::string_view documentKey);

    template <IsJsonSerializable T> [[nodiscard]] T read(const char* moduleName, const T& defaultValue)
    {
        JsonObject moduleConfig = read(moduleName);
        if (moduleConfig.isNull() || moduleConfig.size() == 0)
        {
            return defaultValue;
        }

        return fromJsonObject<T>(moduleConfig);
    }

    template <IsJsonSerializable T>
        requires std::default_initializable<T>
    [[nodiscard]] T read(const char* moduleName)
    {
        return read(moduleName, T{});
    }

    bool write(const char* moduleName, JsonObject moduleConfig);

    template <IsJsonSerializable T> bool write(const char* moduleName, const T& configInstance)
    {
        JsonDocument moduleConfigDocument = toJsonDocument(configInstance);
        JsonObject moduleConfig = moduleConfigDocument.as<JsonObject>();
        return write(moduleName, moduleConfig);
    }

  private:
    [[nodiscard]] std::string documentPath(std::string_view documentKey) const;
    [[nodiscard]] std::string moduleFilePath(const char* moduleName) const;

    JsonDocument doc_;
    FS& filesystem_;
    std::string configPath_;
    bool initialized_ = false;
};

} // namespace PicoLED
