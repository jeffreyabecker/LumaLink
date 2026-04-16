#pragma once

#include <concepts>
#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include <LumaLinkJson.h>
#include <LumaLinkPlatform.h>

namespace lumalink
{

template <typename MessageFactory>
concept DeferredLogMessageFactory =
    std::invocable<MessageFactory&> && std::convertible_to<std::invoke_result_t<MessageFactory&>, std::string>;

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
    std::string message;
    std::vector<std::string> scope;
    platform::time::MonotonicMillis timestamp{};
};

using LogLevelSpec = lumalink::json::spec::enum_string<
    LogLevel,
    lumalink::json::spec::enum_values<
        lumalink::json::spec::enum_value<LogLevel::Trace, "trace", lumalink::json::schema_meta::title<"Trace">>,
        lumalink::json::spec::enum_value<LogLevel::Debug, "debug", lumalink::json::schema_meta::title<"Debug">>,
        lumalink::json::spec::enum_value<LogLevel::Info, "info", lumalink::json::schema_meta::title<"Info">>,
        lumalink::json::spec::enum_value<LogLevel::Warn, "warn", lumalink::json::schema_meta::title<"Warn">>,
        lumalink::json::spec::enum_value<LogLevel::Error, "error", lumalink::json::schema_meta::title<"Error">>,
        lumalink::json::spec::enum_value<
            LogLevel::Critical,
            "critical",
            lumalink::json::schema_meta::title<"Critical">>>>;

inline constexpr std::string_view logLevelToken(const LogLevel value)
{
    switch (value)
    {
        case LogLevel::Trace:
            return "trace";

        case LogLevel::Debug:
            return "debug";

        case LogLevel::Info:
            return "info";

        case LogLevel::Warn:
            return "warn";

        case LogLevel::Error:
            return "error";

        case LogLevel::Critical:
            return "critical";
    }

    return "info";
}

struct MonotonicMillisCodec
{
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state& state)
    {
        static_assert(std::is_same_v<T, platform::time::MonotonicMillis>,
                      "MonotonicMillisCodec only supports MonotonicMillis");
        if (!source.is<std::uint64_t>())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::unexpected_type, state.context,
                                                                       "expected integer"));
        }
        return platform::time::MonotonicMillis{source.as<std::uint64_t>()};
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state&)
    {
        static_assert(std::is_same_v<T, platform::time::MonotonicMillis>,
                      "MonotonicMillisCodec only supports MonotonicMillis");
        destination.set(value.value);
        return {};
    }
};

using MonotonicMillisSpec = json::spec::with_codec<json::spec::integer<>, MonotonicMillisCodec>;

using LogEventSpec = json::spec::object<json::spec::field<"level", LogLevelSpec>,
                                        json::spec::field<"message", json::spec::string<>>,
                                        json::spec::field<"scope", json::spec::array_of<json::spec::string<>>>,
                                        json::spec::field<"tsMs", MonotonicMillisSpec>>;


void nilLogSink(const LogEvent& event);

#ifndef LUMALINK_LOG_MIN_LEVEL
#define LUMALINK_LOG_MIN_LEVEL 6 // Off — override via LUMALINK_LOG_MIN_LEVEL env var at CMake configure time
#endif
static constexpr LogLevel CompileTimeLogMinLevel = static_cast<LogLevel>(LUMALINK_LOG_MIN_LEVEL);

class Logger
{
  public:
    using TimestampProvider = std::function<platform::time::MonotonicMillis()>;
    using SinkCallback = std::function<void(const LogEvent& event)>;

    explicit Logger(TimestampProvider timestampProvider = {});

    void setTimestampProvider(TimestampProvider timestampProvider);
    void setSink(SinkCallback sinkCallback);
    void clearSink();

    static constexpr LogLevel minLevel() { return CompileTimeLogMinLevel; }

    void log(LogEvent event);

    template <typename... Args> void trace(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Trace >= CompileTimeLogMinLevel)
        {
            if (!sinkCallback_)
            {
                return;
            }

            std::vector<std::string> scope = {std::format("{}", args)...};
            log(LogEvent{
                .level = LogLevel::Trace,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope = std::move(scope),
            });
        }
    }

    template <DeferredLogMessageFactory MessageFactory> void trace(MessageFactory&& messageFactory)
    {
        logDeferred(LogLevel::Trace, std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void debug(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Debug >= CompileTimeLogMinLevel)
        {
            if (!sinkCallback_)
            {
                return;
            }

            std::vector<std::string> scope = {std::format("{}", args)...};
            log(LogEvent{
                .level = LogLevel::Debug,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope = std::move(scope),
            });
        }
    }

    template <DeferredLogMessageFactory MessageFactory> void debug(MessageFactory&& messageFactory)
    {
        logDeferred(LogLevel::Debug, std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void info(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Info >= CompileTimeLogMinLevel)
        {
            if (!sinkCallback_)
            {
                return;
            }

            std::vector<std::string> scope = {std::format("{}", args)...};
            log(LogEvent{
                .level = LogLevel::Info,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope = std::move(scope),
            });
        }
    }

    template <DeferredLogMessageFactory MessageFactory> void info(MessageFactory&& messageFactory)
    {
        logDeferred(LogLevel::Info, std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void warn(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Warn >= CompileTimeLogMinLevel)
        {
            if (!sinkCallback_)
            {
                return;
            }

            std::vector<std::string> scope = {std::format("{}", args)...};
            log(LogEvent{
                .level = LogLevel::Warn,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope = std::move(scope),
            });
        }
    }

    template <DeferredLogMessageFactory MessageFactory> void warn(MessageFactory&& messageFactory)
    {
        logDeferred(LogLevel::Warn, std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void error(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Error >= CompileTimeLogMinLevel)
        {
            if (!sinkCallback_)
            {
                return;
            }

            std::vector<std::string> scope = {std::format("{}", args)...};
            log(LogEvent{
                .level = LogLevel::Error,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope = std::move(scope),
            });
        }
    }

    template <DeferredLogMessageFactory MessageFactory> void error(MessageFactory&& messageFactory)
    {
        logDeferred(LogLevel::Error, std::forward<MessageFactory>(messageFactory));
    }

    template <typename... Args> void critical(std::format_string<Args...> format, Args&&... args)
    {
        if constexpr (LogLevel::Critical >= CompileTimeLogMinLevel)
        {
            if (!sinkCallback_)
            {
                return;
            }

            std::vector<std::string> scope = {std::format("{}", args)...};
            log(LogEvent{
                .level = LogLevel::Critical,
                .message = std::format(format, std::forward<Args>(args)...),
                .scope = std::move(scope),
            });
        }
    }

    template <DeferredLogMessageFactory MessageFactory> void critical(MessageFactory&& messageFactory)
    {
        logDeferred(LogLevel::Critical, std::forward<MessageFactory>(messageFactory));
    }

  private:
    template <DeferredLogMessageFactory MessageFactory>
    void logDeferred(LogLevel level, MessageFactory&& messageFactory)
    {
        if (level < CompileTimeLogMinLevel || !sinkCallback_)
        {
            return;
        }

        log(LogEvent{
            .level = level,
            .message = std::string(std::invoke(std::forward<MessageFactory>(messageFactory))),
            .scope = {},
        });
    }

    platform::time::MonotonicMillis timestampNow() const;

    TimestampProvider timestampProvider_{};
    SinkCallback sinkCallback_{};
};

} // namespace lumalink