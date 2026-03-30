#pragma once

#include "platform/HttpServerAdvancedCompat.h"

namespace PicoLED
{

using IByteSource = HttpServerAdvanced::IByteSource;
using IByteSink = HttpServerAdvanced::IByteSink;
using IByteChannel = HttpServerAdvanced::IByteChannel;
using AvailableResult = HttpServerAdvanced::AvailableResult;

using HttpServerAdvanced::AvailableBytes;
using HttpServerAdvanced::ExhaustedResult;
using HttpServerAdvanced::LegacyAvailableFromResult;

} // namespace PicoLED