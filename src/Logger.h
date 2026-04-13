#pragma once

#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <vector>

namespace lumalink
{

enum class LogLevel : uint8_t
{
    Trace,
    Debug,
    Info,
    Warn,
    Error,
    Critical,
};

const char* logLevelName(LogLevel level);

struct LogEvent
{
    LogLevel level = LogLevel::Info;
    std::string message;
    std::vector<std::string> scope;
    uint32_t tsMs = 0;
};

void nilLogSink(const LogEvent& event);

#ifndef LUMALINK_LOG_MIN_LEVEL
#define LUMALINK_LOG_MIN_LEVEL 6 // Off — override via LUMALINK_LOG_MIN_LEVEL env var at CMake configure time
#endif
static constexpr LogLevel CompileTimeLogMinLevel = static_cast<LogLevel>(LUMALINK_LOG_MIN_LEVEL);

class Logger
{
  public:
    using TimestampProvider = std::function<uint32_t()>;
    using SinkCallback = std::function<void(const LogEvent& event)>;

    explicit Logger(TimestampProvider timestampProvider = {});

    void setTimestampProvider(TimestampProvider timestampProvider);
    void setSink(SinkCallback sinkCallback);
    void clearSink();

    static constexpr LogLevel minLevel() { return CompileTimeLogMinLevel; }

    void log(LogEvent event);

    template<typename... Args>
    void trace(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Trace >= CompileTimeLogMinLevel)
        {
            std::vector<std::string> scope = { std::format("{}", args)... };
            log(LogEvent{
                .level   = LogLevel::Trace,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope   = std::move(scope),
            });
        }
    }

    template<typename... Args>
    void debug(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Debug >= CompileTimeLogMinLevel)
        {
            std::vector<std::string> scope = { std::format("{}", args)... };
            log(LogEvent{
                .level   = LogLevel::Debug,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope   = std::move(scope),
            });
        }
    }

    template<typename... Args>
    void info(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Info >= CompileTimeLogMinLevel)
        {
            std::vector<std::string> scope = { std::format("{}", args)... };
            log(LogEvent{
                .level   = LogLevel::Info,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope   = std::move(scope),
            });
        }
    }

    template<typename... Args>
    void warn(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Warn >= CompileTimeLogMinLevel)
        {
            std::vector<std::string> scope = { std::format("{}", args)... };
            log(LogEvent{
                .level   = LogLevel::Warn,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope   = std::move(scope),
            });
        }
    }

    template<typename... Args>
    void error(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Error >= CompileTimeLogMinLevel)
        {
            std::vector<std::string> scope = { std::format("{}", args)... };
            log(LogEvent{
                .level   = LogLevel::Error,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope   = std::move(scope),
            });
        }
    }

    template<typename... Args>
    void critical(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Critical >= CompileTimeLogMinLevel)
        {
            std::vector<std::string> scope = { std::format("{}", args)... };
            log(LogEvent{
                .level   = LogLevel::Critical,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope   = std::move(scope),
            });
        }
    }

  private:
    bool shouldLog(LogLevel level) const;
    uint32_t timestampNow() const;

    TimestampProvider timestampProvider_{};
    SinkCallback sinkCallback_{};
};

} // namespace lumalink