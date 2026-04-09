#pragma once

#include <optional>
#include <utility>

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

#include "kernel/SystemControlService.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiAccessor.h"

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

    [[nodiscard]] bool operator==(const SystemRequest& other) const = default;
};

using SystemRequestActionSpec = lumalink::json::spec::enum_string<SystemRequestAction>;

using SystemRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"action", SystemRequestActionSpec>,
    lumalink::json::spec::field<"brightness", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

class SystemController
{
  public:
    explicit SystemController(const SystemControlService& service) : service_(service) {}

    [[nodiscard]] HandlerResult getSystemStatus(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult setSystemState(HttpRequestContext& context, JsonDocument&& body) const;
    [[nodiscard]] HandlerResult getHardware(HttpRequestContext& context) const;

    [[nodiscard]] bool setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* accessor);

  private:
    [[nodiscard]] static HandlerResult mutationResultResponse(const SystemControlMutationResult& result);

    const SystemControlService& service_;
};

} // namespace lumalink::module::http

namespace lumalink::json::traits
{

template <> struct enum_strings<lumalink::module::http::SystemRequestAction>
{
    static constexpr std::array<enum_mapping_entry<lumalink::module::http::SystemRequestAction>, 3> values{
        {{"brightness", lumalink::module::http::SystemRequestAction::SetGlobalLightBrightness},
         {"shutdown", lumalink::module::http::SystemRequestAction::Shutdown},
         {"reboot", lumalink::module::http::SystemRequestAction::Reboot}}};
};

} // namespace lumalink::json::traits
