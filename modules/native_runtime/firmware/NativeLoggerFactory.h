#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include <filesystem>
#include <vector>
#include <memory>
#include <mutex>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

#include "Logger.h"
#include "LoggerFactory.h"

namespace lumalink::native_runtime::logging
{

class NativeLoggerFactory : public lumalink::logging::ConfigedLoggerFactory
{
  public:
    explicit NativeLoggerFactory(
        TimestampProvider timestampProvider = []() { return platform::time::MonotonicMillis{}; });

    bool installFromPayload(std::string_view payload);
    bool installFromFile(const std::filesystem::path& configFile);
    using ConfigedLoggerFactory::materializeSinksFromConfigs;
    void setLogsRoot(std::filesystem::path logsRoot)
    {
        logsRoot_ = std::move(logsRoot);
        materializeSinksFromConfigs();
    }

  protected:
    void installDefaultConfigs() override;
    bool installFallbackSinkIfNoLoggerConfigs() override;
    lumalink::logging::LogEmitter materializeEmitter(const lumalink::logging::EmitterConfig* config) override;
    lumalink::logging::LogFormatter materializeFormatter(const lumalink::logging::FormatterConfig* config) override;
    std::unique_ptr<lumalink::logging::EmitterConfig> parseEmitter(const std::string& emitterName,
                                                                   const JsonObjectConst& emitterConfig) override;
    std::unique_ptr<lumalink::logging::FormatterConfig> parseFormatter(const std::string& formatterName,
                                                                       const JsonObjectConst& formatterConfig) override;

  private:
    lumalink::logging::LogEmitter buildEmitter(std::shared_ptr<std::ostream> stream, std::string delimiter);

    std::filesystem::path logsRoot_{};
};

} // namespace lumalink::native_runtime::logging

#endif
