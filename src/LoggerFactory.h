#pragma once
#include "Logger.h"
#include <deque>
#include <string>
#include <functional>
#include <map>
#include <memory>
#include <string_view>

#include <ArduinoJson.h>

namespace lumalink
{
using TimestampProvider = std::function<platform::time::MonotonicMillis()>;
using LogFilter = std::function<bool(const LogEvent&)>;
class LoggerFactory : public ILoggerFactory
{
  public:
    explicit LoggerFactory(TimestampProvider timestampProvider = []() { return platform::time::MonotonicMillis{}; });
    void addSink(std::string_view name, SinkCallback callback, LogFilter filter = {});
    void log(LogEvent& event);
    Logger createLogger(std::string_view source) override;

  private:
    struct LoggerSinkEntry
    {
        std::string name;
        SinkCallback callback;
        LogFilter filter;
        bool operator==(const LoggerSinkEntry& other) const
        {
            return callback.target_type() == other.callback.target_type() &&
                   filter.target_type() == other.filter.target_type();
        }
    };

  protected:
    TimestampProvider timestampProvider_;
    std::deque<LoggerSinkEntry> sinks_{};
};

namespace logging
{
using LogFormatter = std::function<std::string(const LogEvent&)>;
using LogEmitter = std::function<void(const std::string&)>;
std::string_view logLevelName(LogLevel level);
std::string formatLogEvent(const LogEvent& event);
std::string formatColoredConsole(const LogEvent& event);
LogFormatter makeDefaultFormatter();
LogFormatter makeColoredConsoleFormatter();

struct EmitterConfig
{
    std::string name;
    std::string type;
    std::optional<std::string> delimiter;
};
struct FormatterConfig
{
    std::string name;
    std::string type;
};

struct SinkConfig
{
    std::string name;
    lumalink::LogLevel level;
    std::string emitter;
    std::string formatter;
};
lumalink::LogLevel parseLogLevel(std::string_view value);
class ConfigedLoggerFactory : public LoggerFactory
{
  public:
    explicit ConfigedLoggerFactory(TimestampProvider timestampProvider);
    bool installFromPayload(const JsonDocument& doc);
    Logger& systemLogger();

  protected:
    std::map<std::string, LogEmitter> emitters_;
    std::map<std::string, LogFormatter> formatters_;
    std::map<std::string, SinkConfig> loggerConfigs_;
    std::map<std::string, std::unique_ptr<EmitterConfig>> emitterConfigs_;
    std::map<std::string, std::unique_ptr<FormatterConfig>> formatterConfigs_;

    std::unique_ptr<Logger> systemLogger_;

    virtual void installDefaultConfigs() = 0;
    void materializeSinksFromConfigs();
    virtual LogEmitter materializeEmitter(const EmitterConfig* config) = 0;
    virtual LogFormatter materializeFormatter(const FormatterConfig* config) = 0;

    virtual std::unique_ptr<EmitterConfig> parseEmitter(const std::string& emitterName,
                                                        const JsonObjectConst& emitterConfig) = 0;
    virtual std::unique_ptr<FormatterConfig> parseFormatter(const std::string& formatterName,
                                                            const JsonObjectConst& formatterConfig) = 0;
    SinkConfig parseSinkConfig(const std::string& sinkName, const JsonObjectConst& sinkConfig);
    LogFilter materializeFilter(const SinkConfig& config);
};
} // namespace logging
} // namespace lumalink