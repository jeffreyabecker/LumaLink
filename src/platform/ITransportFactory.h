#pragma once

#include <memory>

#include <LumaLinkPlatform.h>

namespace PicoLED
{

using ITransportFactory = lumalink::platform::transport::ITransportFactory;
using IServerTransport = lumalink::platform::transport::IServer;
using IClientTransport = lumalink::platform::transport::IClient;
using IPeerTransport = lumalink::platform::transport::IPeer;
using PlatformTransportFactory = lumalink::platform::TransportFactory;

[[nodiscard]] inline std::unique_ptr<ITransportFactory> createPlatformTransportFactory()
{
    return std::make_unique<PlatformTransportFactory>();
}

} // namespace PicoLED