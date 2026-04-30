#pragma once

#include <concepts>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <LumaLinkConfig.h>
#include <LumaLinkPlatform.h>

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

struct LogEvent
{
    LogLevel level = LogLevel::Info;
    std::string_view source;
    std::string message;
    platform::time::MonotonicMillis timestamp{};
};

using LoggerInvocation = std::function<void(LogEvent& event)>;

template <typename MessageFactory>
concept MessageFactoryForLog =
    std::invocable<MessageFactory> && (std::convertible_to<std::invoke_result_t<MessageFactory>, std::string>);

class Logger
{
  private:
    std::string_view source_{};
    LoggerInvocation sinkCallback_{};

  public:
    explicit Logger(std::string_view source, LoggerInvocation callback)
        : source_(source), sinkCallback_(std::move(callback))
    {
    }

    static constexpr LogLevel minLevel() { return lumalink::CompileTimeLogMinLevel; }

    void log(LogEvent event)
    {
        if (event.level < lumalink::CompileTimeLogMinLevel)
        {
            return;
        }
        sinkCallback_(event);
    }
    template <LogLevel level, typename... Args> void log(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (level >= lumalink::CompileTimeLogMinLevel)
        {
            log(LogEvent{
                .level = level, .source = source_, .message = std::format(format, std::forward<Args>(args)...)});
        }
    }

    template <LogLevel level, MessageFactoryForLog MessageFactory> void logIf(MessageFactory&& messageFactory)
    {
        if constexpr (level >= lumalink::CompileTimeLogMinLevel)
        {
            auto result = messageFactory();
            log(LogEvent{.level = level, .source = source_, .message = std::move(result)});
        }
    }
};

class ILoggerFactory
{
  public:
    virtual ~ILoggerFactory() = default;
    virtual Logger createLogger(std::string_view source) = 0;
};

} // namespace lumalink