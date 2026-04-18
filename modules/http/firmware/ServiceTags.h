#pragma once
#include <string_view>
namespace lumalink::service_tags
{
static constexpr std::string_view HttpModuleState = "http.module.state";
static constexpr std::string_view HttpClock = "http.module.clock";
static constexpr std::string_view HttpServer = "http.module.server";
static constexpr std::string_view HttpOpenApi = "http.module.openapi";
static constexpr std::string_view HttpRenderingService = "http.module.rendering-service";
static constexpr std::string_view HttpRenderingController = "http.module.rendering-controller";
static constexpr std::string_view HttpSystemController = "http.module.system-controller";
static constexpr std::string_view HttpRoutesBound = "http.module.routes-bound";
}