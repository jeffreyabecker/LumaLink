#pragma once

#include <memory>

#include <LumaLinkPlatform.h>

namespace PicoLED
{

using ITransportFactory = lumalink::platform::transport::ITransportFactory;
using IServerTransport = lumalink::platform::transport::IServer;
using IClientTransport = lumalink::platform::transport::IClient;
using IPeerTransport = lumalink::platform::transport::IPeer;

} // namespace PicoLED