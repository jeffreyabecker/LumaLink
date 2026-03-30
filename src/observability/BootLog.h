#pragma once

#include "observability/Logger.h"

namespace PicoLED
{

void installBootLogSink(Logger& logger, Logger::SinkCallback adapterSink = {});

} // namespace PicoLED