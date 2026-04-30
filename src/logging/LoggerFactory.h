#pragma once

#include "../Logger.h"

#include "LoggerRegistry.h"
namespace lumalink::logging
{

using TimestampProvider = std::function<platform::time::MonotonicMillis()>;
using LogFilter = std::function<bool(const LogEvent&)>;
class LoggerFactory : public ILoggerFactory
{
  public:
    explicit LoggerFactory(TimestampProvider timestampProvider = []() { return platform::time::MonotonicMillis{}; });
    void configure(LoggerRegistry& registry);
    void log(LogEvent& event)
    {
        event.timestamp = timestampProvider_();
        for (const LoggerSinkEntry& entry : sinks_)
        {
            if (!entry.filter || entry.filter(event))
            {
                entry.callback(event);
                return;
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
    struct LoggerSinkEntry
    {
        std::string_view name;
        LoggerInvocation callback;
        LogFilter filter;
        bool operator==(const LoggerSinkEntry& other) const
        {
            return callback.target_type() == other.callback.target_type() &&
                   filter.target_type() == other.filter.target_type();
        }
    };

  protected:
    TimestampProvider timestampProvider_;
    std::vector<LoggerSinkEntry> sinks_{};
};

} // namespace lumalink::logging