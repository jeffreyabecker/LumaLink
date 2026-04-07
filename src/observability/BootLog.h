#pragma once

#include "observability/Logger.h"

namespace lumalink
{

void installBootLogSink(Logger& logger, Logger::SinkCallback adapterSink = {});

} // namespace lumalink