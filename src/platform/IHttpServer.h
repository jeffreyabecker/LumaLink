#pragma once

#include "platform/HttpServerAdvancedCompat.h"

namespace PicoLED
{

using HttpServer = HttpServerAdvanced::HttpServerBase;
using FriendlyHttpServer = HttpServerAdvanced::FriendlyWebServer<HttpServerAdvanced::HttpServerBase>;
using HttpServerConfig = HttpServerAdvanced::WebServerConfig;

} // namespace PicoLED