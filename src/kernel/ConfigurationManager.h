#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <FS.h>

#include "util/Json.h"

namespace PicoLED
{

    class ConfigurationManager
    {
    public:
        explicit ConfigurationManager(FS &filesystem, const char *configPath);

        bool begin();
        [[nodiscard]] bool ready() const;
        [[nodiscard]] JsonObject read(const char *moduleName);

        template <typename T, typename = std::enable_if_t<IsJsonSerializable<T>::value>>
        [[nodiscard]] T read(const char *moduleName, const T &defaultValue)
        {
            JsonObject moduleConfig = read(moduleName);
            if (moduleConfig.isNull() || moduleConfig.size() == 0)
            {
                return defaultValue;
            }

            return fromJsonObject<T>(moduleConfig);
        }

        bool write(const char *moduleName, JsonObject moduleConfig);

        template <typename T, typename = std::enable_if_t<IsJsonSerializable<T>::value>>
        bool write(const char *moduleName, const T &configInstance)
        {
            JsonObject moduleConfig = toJsonObject(configInstance);
            return write(moduleName, moduleConfig);
        }

    private:
        [[nodiscard]] String moduleFilePath(const char *moduleName) const;

        JsonDocument doc_;
        FS &filesystem_;
        const char *configPath_;
        bool initialized_ = false;
    };

} // namespace PicoLED
