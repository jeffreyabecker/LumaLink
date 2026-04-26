#pragma once
#include "Logger.h"
#include <deque>

namespace lumalink
{
using TimestampProvider = std::function<platform::time::MonotonicMillis()>;

class LoggerFactory : public ILoggerFactory
{
  private:
    struct LoggerSinkEntry
    {
        std::string_view name;
        SinkCallback callback;
        std::function<bool(const LogEvent&)> filter;
        bool operator==(const LoggerSinkEntry& other) const
        {
            return callback.target_type() == other.callback.target_type() &&
                   filter.target_type() == other.filter.target_type();
        }
    };

  public:
    explicit LoggerFactory(TimestampProvider timestampProvider = []() { return platform::time::MonotonicMillis{}; })
        : timestampProvider_(std::move(timestampProvider))
    {
    }
    void addSink(std::string_view name, SinkCallback callback, std::function<bool(const LogEvent&)> filter = {})
    {
        if (!callback)
        {
            return;
        }
        if (!filter)
        {
            filter = [](const LogEvent&) { return true; };
        }
        sinks_.push_front(LoggerSinkEntry{name, std::move(callback), std::move(filter)});
    }

    void log(LogEvent& event)
    {
        event.timestamp = timestampProvider_();
        for (const LoggerSinkEntry& entry : sinks_)
        {
            if (!entry.filter || entry.filter(event))
            {
                entry.callback(event);
                return; // we should stop logging once the event is handled
            }
        }
    }
    Logger createLogger(std::string_view source) override
    {
        return Logger(source,
                      [this, source](LogEvent& event)
                      {
                          event.source = source;
                          log(event);
                      });
    }

  private:
    TimestampProvider timestampProvider_;
    std::deque<LoggerSinkEntry> sinks_{};
};
} // namespace lumalink