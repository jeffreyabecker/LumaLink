#pragma once
#include <string_view>

namespace lumalink::service_tags
{
static constexpr std::string_view HttpClock = "http.clock";
static constexpr std::string_view HttpServer = "http.server";
static constexpr std::string_view HttpServerBase = "http.server-base";
static constexpr std::string_view HttpOpenApi = "http.openapi";
static constexpr std::string_view HttpRenderingService = "http.rendering-service";
static constexpr std::string_view HttpRenderingController = "http.rendering-controller";
static constexpr std::string_view HttpSystemController = "http.system-controller";
static constexpr std::string_view HttpServerConfig = "http.server-config";
static constexpr std::string_view HttpListenPort = "http.listen-port";
} // namespace lumalink::service_tags