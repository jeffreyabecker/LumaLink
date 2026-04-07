#pragma once

#include "observability/Logger.h"

namespace LumaLink
{

void installBootLogSink(Logger& logger, Logger::SinkCallback adapterSink = {});

} // namespace LumaLink