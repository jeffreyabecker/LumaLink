#include "observability/Logger.h"

#include <algorithm>
#include <utility>

namespace PicoLED
{

namespace
{

LogEvent makeEvent(LogLevel level,
                   std::string message,
                   std::optional<std::string> scope,
                   uint32_t correlationId)
{
    return LogEvent{
        .correlationId = correlationId,
        .level = level,
        .message = std::move(message),
        .scope = std::move(scope),
        .tsMs = 0,
    };
}

} // namespace

const char* logLevelName(LogLevel level)
{
    switch (level)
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

void nilLogSink(const LogEvent& event)
{
    (void)event;
}

Logger::Logger(TimestampProvider timestampProvider, std::size_t capacity)
    : timestampProvider_(timestampProvider),
      capacity_(std::clamp<std::size_t>(capacity, 1, LogRingMaxCapacity))
{
}

void Logger::setTimestampProvider(TimestampProvider timestampProvider)
{
    timestampProvider_ = timestampProvider;
}

void Logger::setSink(SinkCallback sinkCallback)
{
    sinkCallback_ = std::move(sinkCallback);
}

void Logger::clearSink()
{
    sinkCallback_ = {};
}

void Logger::setMinLevel(LogLevel minLevel)
{
    minLevel_ = minLevel;
}

LogLevel Logger::minLevel() const
{
    return minLevel_;
}

std::size_t Logger::capacity() const
{
    return capacity_;
}

std::size_t Logger::size() const
{
    return count_;
}

uint32_t Logger::droppedCount() const
{
    return droppedCount_;
}

uint32_t Logger::totalCount() const
{
    return totalCount_;
}

uint32_t Logger::countForLevel(LogLevel level) const
{
    return countsByLevel_[levelIndex(level)];
}

void Logger::log(LogEvent event)
{
    if (!shouldLog(event.level))
    {
        return;
    }

    if (event.tsMs == 0)
    {
        event.tsMs = timestampNow();
    }

    const std::size_t index = (count_ < capacity_) ? ((head_ + count_) % capacity_) : head_;
    if (count_ < capacity_)
    {
        count_ += 1;
    }
    else
    {
        head_ = (head_ + 1) % capacity_;
        droppedCount_ += 1;
    }

    totalCount_ += 1;
    countsByLevel_[levelIndex(event.level)] += 1;
    ring_[index] = std::move(event);

    if (sinkCallback_)
    {
        sinkCallback_(ring_[index]);
    }
}

void Logger::trace(std::string message, std::optional<std::string> scope, uint32_t correlationId)
{
    log(makeEvent(LogLevel::Trace, std::move(message), std::move(scope), correlationId));
}

void Logger::debug(std::string message, std::optional<std::string> scope, uint32_t correlationId)
{
    log(makeEvent(LogLevel::Debug, std::move(message), std::move(scope), correlationId));
}

void Logger::info(std::string message, std::optional<std::string> scope, uint32_t correlationId)
{
    log(makeEvent(LogLevel::Info, std::move(message), std::move(scope), correlationId));
}

void Logger::warn(std::string message, std::optional<std::string> scope, uint32_t correlationId)
{
    log(makeEvent(LogLevel::Warn, std::move(message), std::move(scope), correlationId));
}

void Logger::error(std::string message, std::optional<std::string> scope, uint32_t correlationId)
{
    log(makeEvent(LogLevel::Error, std::move(message), std::move(scope), correlationId));
}

void Logger::critical(std::string message, std::optional<std::string> scope, uint32_t correlationId)
{
    log(makeEvent(LogLevel::Critical, std::move(message), std::move(scope), correlationId));
}

std::size_t Logger::snapshot(std::span<LogEvent> destination) const
{
    std::size_t writeCount = 0;
    for (std::size_t index = 0; index < count_; ++index)
    {
        const std::size_t ringIndex = (head_ + index) % capacity_;
        if (writeCount < destination.size())
        {
            destination[writeCount] = ring_[ringIndex];
        }

        writeCount += 1;
    }

    return writeCount;
}

bool Logger::shouldLog(LogLevel level) const
{
    return static_cast<uint8_t>(level) >= static_cast<uint8_t>(minLevel_);
}

uint32_t Logger::timestampNow() const
{
    if (timestampProvider_ == nullptr)
    {
        return 0;
    }

    return timestampProvider_();
}

} // namespace PicoLED