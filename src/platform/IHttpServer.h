#pragma once

#include <lumalink/http/LumaLinkHttp.h>

namespace PicoLED
{

using HttpServer = lumalink::http::server::HttpServerBase;
using FriendlyHttpServer = lumalink::http::server::FriendlyWebServer<lumalink::http::server::HttpServerBase>;
using HttpServerConfig = lumalink::http::server::WebServerConfig;

} // namespace PicoLED