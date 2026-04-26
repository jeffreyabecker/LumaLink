#include "Logger.h"

namespace lumalink
{

void nilLogSink(const LogEvent& event)
{
    (void)event;
}

Logger::Logger(TimestampProvider timestampProvider) : timestampProvider_(timestampProvider)
{
}

void Logger::setSource(const std::string_view source)
{
    source_ = source;
}

std::string_view Logger::source() const
{
    return source_;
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
    if (event.level < CompileTimeLogMinLevel || !sinkCallback_)
    {
        return;
    }

    if (event.timestamp.value == 0)
    {
        event.timestamp = timestampNow();
    }

    sinkCallback_(event);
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