#pragma once

#include <LumaLinkPlatform.h>

namespace PicoLED
{

using IByteSource = lumalink::platform::buffers::IByteSource;
using IByteSink = lumalink::platform::buffers::IByteSink;
using IByteChannel = lumalink::platform::buffers::IByteChannel;
using AvailableResult = lumalink::platform::buffers::AvailableResult;

using lumalink::platform::buffers::AvailableBytes;
using lumalink::platform::buffers::ExhaustedResult;
using lumalink::platform::buffers::LegacyAvailableFromResult;

} // namespace PicoLED