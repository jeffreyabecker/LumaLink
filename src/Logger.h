#pragma once

#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <vector>
#include <LumaLinkJson.h>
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
    std::string message;
    std::vector<std::string> scope;
    platform::time::MonotonicMillis timestamp;
};

struct LogLevelSpec : json::enum_codec<LogLevelSpec, LogLevel>
{
    static constexpr std::array<json::traits::enum_mapping_entry<LogLevel>, 6> values{{
        {"trace", LogLevel::Trace},
        {"debug", LogLevel::Debug},
        {"info", LogLevel::Info},
        {"warn", LogLevel::Warn},
        {"error", LogLevel::Error},
        {"critical", LogLevel::Critical},
    }};

    static LogLevel get_enum_value(const std::string_view name)
    {
        for (const auto& entry : values)
        {
            if (entry.token == name)
            {
                return entry.value;
            }
        }
        return LogLevel::Info; // default
    }
    static constexpr std::string_view get_token(LogLevel value)
    {
        for (const auto& entry : values)
        {
            if (entry.value == value)
            {
                return entry.token;
            }
        }
        return "info"; // default
    }
};

struct MonotonicMillisCodec
{
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state& state)
    {
        static_assert(std::is_same_v<T, platform::time::MonotonicMillis>,
                      "MonotonicMillisCodec only supports MonotonicMillis");
        if (!source.is<std::uint64_t>())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(
                json::error_code::unexpected_type, state.context, "expected integer"));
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

using LogEventSpec = json::spec::object<
    json::spec::field<"level", json::spec::enum_string<LogLevelSpec>>,
    json::spec::field<"message", json::spec::string<>>,
    json::spec::field<"scope", json::spec::array_of<json::spec::string<>>>,
    json::spec::field<"tsMs", MonotonicMillisSpec>>;

const char* logLevelName(LogLevel level);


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
    platform::time::MonotonicMillis timestampNow() const;

    TimestampProvider timestampProvider_{};
    SinkCallback sinkCallback_{};
};

} // namespace lumalink