#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>

namespace PicoLED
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

enum class LogSinkKind : uint8_t
{
    Nil = 0,
    Serial = 1,
};

[[nodiscard]] const char* logLevelName(LogLevel level);

struct LogEvent
{
    uint32_t correlationId = 0;
    LogLevel level = LogLevel::Info;
    std::string message;
    std::optional<std::string> scope;
    uint32_t tsMs = 0;
};

void nilLogSink(const LogEvent& event);

#ifndef PICOLED_LOG_RING_MAX_CAPACITY
#define PICOLED_LOG_RING_MAX_CAPACITY 64
#endif
static constexpr std::size_t LogRingMaxCapacity = PICOLED_LOG_RING_MAX_CAPACITY;

class Logger
{
public:
    using TimestampProvider = uint32_t (*)();
    using SinkCallback = std::function<void(const LogEvent& event)>;

    explicit Logger(TimestampProvider timestampProvider = nullptr, std::size_t capacity = LogRingMaxCapacity);

    void setTimestampProvider(TimestampProvider timestampProvider);
    void setSink(SinkCallback sinkCallback);
    void clearSink();
    void setMinLevel(LogLevel minLevel);

    [[nodiscard]] LogLevel minLevel() const;
    [[nodiscard]] std::size_t capacity() const;
    [[nodiscard]] std::size_t size() const;
    [[nodiscard]] uint32_t droppedCount() const;
    [[nodiscard]] uint32_t totalCount() const;
    [[nodiscard]] uint32_t countForLevel(LogLevel level) const;

    void log(LogEvent event);

    void trace(std::string message,
               std::optional<std::string> scope = std::nullopt,
               uint32_t correlationId = 0);
    void debug(std::string message,
               std::optional<std::string> scope = std::nullopt,
               uint32_t correlationId = 0);
    void info(std::string message,
              std::optional<std::string> scope = std::nullopt,
              uint32_t correlationId = 0);
    void warn(std::string message,
              std::optional<std::string> scope = std::nullopt,
              uint32_t correlationId = 0);
    void error(std::string message,
               std::optional<std::string> scope = std::nullopt,
               uint32_t correlationId = 0);
    void critical(std::string message,
                  std::optional<std::string> scope = std::nullopt,
                  uint32_t correlationId = 0);

    [[nodiscard]] std::size_t snapshot(std::span<LogEvent> destination) const;

private:
    static constexpr std::size_t LevelCount = 6;

    [[nodiscard]] bool shouldLog(LogLevel level) const;
    [[nodiscard]] uint32_t timestampNow() const;
    static constexpr std::size_t levelIndex(LogLevel level)
    {
        return static_cast<std::size_t>(level);
    }

    TimestampProvider timestampProvider_ = nullptr;
    SinkCallback sinkCallback_{};
    LogLevel minLevel_ = LogLevel::Info;
    std::size_t capacity_ = LogRingMaxCapacity;
    std::size_t head_ = 0;
    std::size_t count_ = 0;
    uint32_t droppedCount_ = 0;
    uint32_t totalCount_ = 0;
    std::array<uint32_t, LevelCount> countsByLevel_{};
    std::array<LogEvent, LogRingMaxCapacity> ring_{};
};

} // namespace PicoLED