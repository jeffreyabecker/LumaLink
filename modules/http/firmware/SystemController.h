#pragma once

#include <optional>
#include <utility>

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

#include "SystemControlService.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiBuilder.h"

namespace lumalink::module::http
{
enum class SystemRequestAction
{
    SetGlobalLightBrightness,
    Shutdown,
    Reboot,
};
struct SystemRequest
{
    SystemRequestAction action;
    std::optional<uint32_t> brightness = std::nullopt;

    bool operator==(const SystemRequest& other) const = default;
};

using SystemRequestActionSpec = lumalink::json::spec::enum_string<
    SystemRequestAction,
    lumalink::json::spec::enum_values<
        lumalink::json::spec::enum_value<SystemRequestAction::SetGlobalLightBrightness, "brightness",
                                         lumalink::json::schema_meta::title<"Brightness">>,
        lumalink::json::spec::enum_value<SystemRequestAction::Shutdown, "shutdown",
                                         lumalink::json::schema_meta::title<"Shutdown">>,
        lumalink::json::spec::enum_value<SystemRequestAction::Reboot, "reboot",
                                         lumalink::json::schema_meta::title<"Reboot">>>>;

using SystemRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"action", SystemRequestActionSpec>,
    lumalink::json::spec::field<"brightness", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

class SystemController
{
  public:
    explicit SystemController(const SystemControlService& service) : service_(service) {}

    HandlerResult getSystemStatus(HttpRequestContext& context) const;
    HandlerResult setSystemState(HttpRequestContext& context, JsonDocument&& body) const;
    HandlerResult getHardware(HttpRequestContext& context) const;

    bool setupHttp(lumalink::http::server::WebServerConfig& httpConfig);
    bool setupOpenApi(openapi::OpenApiBuilder& accessor);

  private:
    static HandlerResult mutationResultResponse(const SystemControlMutationResult& result);

    const SystemControlService& service_;
};

} // namespace lumalink::module::http
