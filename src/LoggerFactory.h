#pragma once
#include "Logger.h"

namespace lumalink
{
using TimestampProvider = std::function<platform::time::MonotonicMillis()>;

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

class LoggerFactory : public ILoggerFactory
{
  public:
    explicit LoggerFactory(TimestampProvider timestampProvider = []() { return platform::time::MonotonicMillis{}; })
        : timestampProvider_(std::move(timestampProvider))
    {
    }
    void addSink(std::string_view name, SinkCallback callback, std::function<bool(const LogEvent&)> filter = {})
    {
        sinks_.push_back(LoggerSinkEntry{name, std::move(callback), std::move(filter)});
    }
    void addSink(LoggerSinkEntry entry) { sinks_.push_back(std::move(entry)); }

    void log(LogEvent& event)
    {
        event.timestamp = timestampProvider_();
        for (const LoggerSinkEntry& entry : sinks_)
        {
            if (!entry.filter || entry.filter(event))
            {
                entry.callback(event);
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
    std::vector<LoggerSinkEntry> sinks_{};
};
} // namespace lumalink