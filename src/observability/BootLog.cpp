#include "observability/BootLog.h"

#include "PicoLedConfig.h"

namespace PicoLED
{

void installBootLogSink(Logger& logger, Logger::SinkCallback adapterSink)
{
    switch (static_cast<LogSinkKind>(BootLogSink))
    {
        case LogSinkKind::Nil:
            logger.setSink(nilLogSink);
            return;
        case LogSinkKind::Serial:
            logger.setSink(adapterSink ? std::move(adapterSink) : Logger::SinkCallback(nilLogSink));
            return;
    }

    logger.setSink(adapterSink ? std::move(adapterSink) : Logger::SinkCallback(nilLogSink));
}

} // namespace PicoLED