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

struct SystemRequestActionCodec : json::enum_codec<SystemRequestActionCodec, SystemRequestAction>
{
    static constexpr std::array<json::traits::enum_mapping_entry<SystemRequestAction>, 3> values{{
        {"brightness", SystemRequestAction::SetGlobalLightBrightness},
        {"shutdown",   SystemRequestAction::Shutdown},
        {"reboot",     SystemRequestAction::Reboot},
    }};
};

using SystemRequestActionSpec = json::spec::enum_string<SystemRequestActionCodec>;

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

     bool setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* accessor);

  private:
     static HandlerResult mutationResultResponse(const SystemControlMutationResult& result);

    const SystemControlService& service_;
};

} // namespace lumalink::module::http


