#include "kernel/Logger.h"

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
    if (!shouldLog(event.level))
    {
        return;
    }

    if (event.tsMs == 0)
    {
        event.tsMs = timestampNow();
    }

    if (sinkCallback_)
    {
        sinkCallback_(event);
    }
}

bool Logger::shouldLog(LogLevel level) const
{
    return static_cast<uint8_t>(level) >= static_cast<uint8_t>(CompileTimeLogMinLevel);
}

uint32_t Logger::timestampNow() const
{
    if (!timestampProvider_)
    {
        return 0;
    }

    return timestampProvider_();
}

} // namespace lumalink