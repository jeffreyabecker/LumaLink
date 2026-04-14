#include "Logger.h"

namespace lumalink
{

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

Logger::Logger(TimestampProvider timestampProvider)
    : timestampProvider_(timestampProvider)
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

void Logger::log(LogEvent event)
{
    if(event.level < CompileTimeLogMinLevel)
    {
        return;
    }
    if (event.timestamp.value == 0)
    {
        event.timestamp = timestampNow();
    }

    if (sinkCallback_)
    {
        sinkCallback_(event);
    }
}

lumalink::platform::time::MonotonicMillis Logger::timestampNow() const
{
    if (!timestampProvider_)
    {
        return {};
    }

    return timestampProvider_();
}

} // namespace lumalink