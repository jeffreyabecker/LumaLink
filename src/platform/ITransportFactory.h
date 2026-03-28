#pragma once

#include <pipeline/TransportInterfaces.h>

namespace PicoLED
{

using ITransportFactory = HttpServerAdvanced::ITransportFactory;
using IServerTransport = HttpServerAdvanced::IServer;
using IClientTransport = HttpServerAdvanced::IClient;
using IPeerTransport = HttpServerAdvanced::IPeer;

} // namespace PicoLED