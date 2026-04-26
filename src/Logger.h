#pragma once

#include <concepts>
#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <LumaLinkConfig.h>
#include <LumaLinkPlatform.h>

namespace lumalink
{

using DeferredLogMessageWithContext = std::pair<std::string, std::vector<std::string>>;

template <typename MessageResult>
concept DeferredLogMessageResult =
    std::convertible_to<MessageResult, std::string> ||
    std::same_as<std::remove_cvref_t<MessageResult>, DeferredLogMessageWithContext>;

template <typename MessageFactory>
concept DeferredLogMessageFactory =
    std::invocable<MessageFactory&> && DeferredLogMessageResult<std::invoke_result_t<MessageFactory&>>;

enum class LogLevel : uint8_t
{
    Trace,
    Debug,
    Info,
    Warn,
    Error,
    Critical,
};

struct LogEvent
{
    LogLevel level = LogLevel::Info;
    std::string_view source;
    std::string message;
    platform::time::MonotonicMillis timestamp{};
};

void nilLogSink(const LogEvent& event);

class Logger
{
  public:
    using TimestampProvider = std::function<platform::time::MonotonicMillis()>;
    using SinkCallback = std::function<void(const LogEvent& event)>;

    explicit Logger(TimestampProvider timestampProvider = {});

    void setSource(std::string_view source);
    std::string_view source() const;
    void setTimestampProvider(TimestampProvider timestampProvider);
    void setSink(SinkCallback sinkCallback);
    void clearSink();

    static constexpr LogLevel minLevel() { return CompileTimeLogMinLevel; }

    void log(LogEvent event);

    template <typename... Args> void trace(std::format_string<Args...> format, Args&&... args)
    {
        logFormatted<LogLevel::Trace>(format, std::forward<Args>(args)...);
    }

    template <DeferredLogMessageFactory MessageFactory> void trace(MessageFactory&& messageFactory)
    {
        logDeferred<LogLevel::Trace>(std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void debug(std::format_string<Args...> format, Args&&... args)
    {
        logFormatted<LogLevel::Debug>(format, std::forward<Args>(args)...);
    }

    template <DeferredLogMessageFactory MessageFactory> void debug(MessageFactory&& messageFactory)
    {
        logDeferred<LogLevel::Debug>(std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void info(std::format_string<Args...> format, Args&&... args)
    {
        logFormatted<LogLevel::Info>(format, std::forward<Args>(args)...);
    }

    template <DeferredLogMessageFactory MessageFactory> void info(MessageFactory&& messageFactory)
    {
        logDeferred<LogLevel::Info>(std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void warn(std::format_string<Args...> format, Args&&... args)
    {
        logFormatted<LogLevel::Warn>(format, std::forward<Args>(args)...);
    }

    template <DeferredLogMessageFactory MessageFactory> void warn(MessageFactory&& messageFactory)
    {
        logDeferred<LogLevel::Warn>(std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void error(std::format_string<Args...> format, Args&&... args)
    {
        logFormatted<LogLevel::Error>(format, std::forward<Args>(args)...);
    }

    template <DeferredLogMessageFactory MessageFactory> void error(MessageFactory&& messageFactory)
    {
        logDeferred<LogLevel::Error>(std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void critical(std::format_string<Args...> format, Args&&... args)
    {
        logFormatted<LogLevel::Critical>(format, std::forward<Args>(args)...);
    }

    template <DeferredLogMessageFactory MessageFactory> void critical(MessageFactory&& messageFactory)
    {
        logDeferred<LogLevel::Critical>(std::forward<MessageFactory>(messageFactory));
    }

  private:
    template <LogLevel Level, typename... Args>
    void logFormatted(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (Level < CompileTimeLogMinLevel)
        {
            return;
        }

        if (!sinkCallback_)
        {
            return;
        }

        log(LogEvent{
            .level = Level,
            .source = source_,
            .message = std::format(format, std::forward<Args>(args)...),
        });
    }

    template <LogLevel Level, DeferredLogMessageFactory MessageFactory>
    void logDeferred(MessageFactory&& messageFactory)
    {
        if constexpr (Level < CompileTimeLogMinLevel)
        {
            return;
        }

        if (!sinkCallback_)
        {
            return;
        }

        log(makeDeferredEvent(Level, std::invoke(std::forward<MessageFactory>(messageFactory))));
    }

    template <typename MessageResult> LogEvent makeDeferredEvent(LogLevel level, MessageResult&& messageResult)
    {
        if constexpr (std::convertible_to<MessageResult, std::string>)
        {
            return LogEvent{
                .level = level,
                .source = source_,
                .message = std::string(std::forward<MessageResult>(messageResult)),
            };
        }
        else
        {
            DeferredLogMessageWithContext normalized = std::forward<MessageResult>(messageResult);
            (void)normalized.second;
            return LogEvent{
                .level = level,
                .source = source_,
                .message = std::move(normalized.first),
            };
        }
    }

    platform::time::MonotonicMillis timestampNow() const;

    std::string_view source_{};
    TimestampProvider timestampProvider_{};
    SinkCallback sinkCallback_{};
};

} // namespace lumalink