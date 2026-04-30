#pragma once

#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include <ArduinoJson.h>

#include "NativeLoggerRegistry.h"

namespace lumalink::native_runtime::logging
{

class NativeLoggerConfigParser
{
  public:
    std::expected<void, std::string> populateRegistryFromPayload(std::string_view payload,
                                                                 NativeLoggerRegistry& registry);
    std::expected<void, std::string> populateRegistryFromJson(const JsonObjectConst& root,
                                                              NativeLoggerRegistry& registry);

  private:
    std::expected<void, std::string> parseEmitters(const JsonObjectConst& emittersObject,
                                                   NativeLoggerRegistry& registry);
    std::expected<void, std::string> parseFormatters(const JsonObjectConst& formattersObject,
                                                     NativeLoggerRegistry& registry);
    std::expected<void, std::string> parseLoggers(const JsonObjectConst& loggersObject,
                                                  NativeLoggerRegistry& registry);

    std::expected<std::unique_ptr<EmitterDefinition>, std::string>
    parseEmitterDefinition(const std::string& emitterName, const JsonObjectConst& emitterObject);

    std::expected<std::unique_ptr<FormatterDefinition>, std::string>
    parseFormatterDefinition(const std::string& formatterName, const JsonObjectConst& formatterObject);

    std::expected<std::unique_ptr<LoggerDefinition>, std::string>
    parseLoggerDefinition(const std::string& loggerName, const JsonObjectConst& loggerObject, NativeLoggerRegistry& registry);

    std::expected<std::string, std::string> resolveEmitterReference(const std::string& loggerName,
                                                                    const JsonVariantConst& emitterValue,
                                                                    NativeLoggerRegistry& registry);

    std::expected<std::string, std::string> resolveFormatterReference(const std::string& loggerName,
                                                                      const JsonVariantConst& formatterValue,
                                                                      NativeLoggerRegistry& registry);

    std::shared_ptr<std::mutex> consoleMutex() const;
    std::shared_ptr<std::mutex> fileMutexForPath(const std::string& path);
    static std::shared_ptr<std::ostream> consoleStreamForName(std::string_view streamName);

    std::unordered_map<std::string, std::shared_ptr<std::mutex>> fileMutexes_{};
};

} // namespace lumalink::native_runtime::logging