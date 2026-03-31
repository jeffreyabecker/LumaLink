#pragma once

#include <memory>

#include "platform/HttpServerAdvancedCompat.h"

namespace PicoLED
{

using ITransportFactory = HttpServerAdvanced::ITransportFactory;
using IServerTransport = HttpServerAdvanced::IServer;
using IClientTransport = HttpServerAdvanced::IClient;
using IPeerTransport = HttpServerAdvanced::IPeer;
using PlatformTransportFactory = httpadv::v1::platform::TransportFactory;

[[nodiscard]] inline std::unique_ptr<ITransportFactory> createPlatformTransportFactory()
{
    return std::make_unique<PlatformTransportFactory>();
}

} // namespace PicoLED