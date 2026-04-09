#pragma once

#include <optional>
#include <utility>

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

#include "kernel/SystemControlService.h"
#include "modules/http/firmware/HttpCommon.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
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

class HttpSystemController
{
  public:
    explicit HttpSystemController(const SystemControlService& service) : service_(service) {}

    [[nodiscard]] lumalink::http::handlers::HandlerResult getSystemStatus() const
    {
        SystemStatus snapshot = service_.getSystemStatus();
        return jsonResponse<SystemStatus, SystemStatusSpec>(lumalink::http::core::HttpStatus::Ok(), snapshot);
    }

    [[nodiscard]] lumalink::http::handlers::HandlerResult setSystemState(JsonDocument&& body) const
    {
        const auto request = lumalink::json::deserialize<SystemRequest, SystemRequestSpec>(body.as<JsonVariantConst>());
        if (!request.has_value())
        {
            return parserErrorResponse(request.error());
        }

        switch (request->action)
        {
            case SystemRequestAction::SetGlobalLightBrightness:
                if (!request->brightness.has_value() ||
                    request->brightness.value() > service_.getSystemStatus().maxBrightness)
                {
                    return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "InvalidBrightnessValue",
                                           "Brightness value is required for SetGlobalLightBrightness action and "
                                           "must be within the valid range");
                }
                if (request->brightness.value() == 0)
                {
                    // Treat brightness of 0 as a request to turn off the global light
                    return mutationResultResponse(service_.setGlobalLightPower(false));
                }
                return mutationResultResponse(service_.setGlobalBrightness(request->brightness.value()));
            case SystemRequestAction::Shutdown:
                return mutationResultResponse(service_.requestShutdown());
            case SystemRequestAction::Reboot:
                return mutationResultResponse(service_.requestReboot());
        }

        return internalServerErrorResponse("Unhandled system request action");
    }

    [[nodiscard]] lumalink::http::handlers::HandlerResult getHardware() const
    {
        HardwareSnapshot responseView{
            .resourcePools =
                std::vector<HardwareResourcePool>(service_.resourcePools().begin(), service_.resourcePools().end()),
            .allocations =
                std::vector<HardwareAllocation>(service_.allocations().begin(), service_.allocations().end()),
        };
        return jsonResponse<HardwareSnapshot, HardwareSnapshotSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                                    responseView);
    }

    [[nodiscard]] bool setup(lumalink::http::server::WebServerConfig& httpConfig,
                             http::openapi::ModuleOpenApiBuilder* accessor);

  private:
    [[nodiscard]] static lumalink::http::handlers::HandlerResult
    mutationResultResponse(const SystemControlMutationResult& result)
    {
        lumalink::http::core::HttpStatus status = lumalink::http::core::HttpStatus::BadRequest();
        switch (result.outcome)
        {
            case SystemControlMutationOutcome::Updated:
                status = lumalink::http::core::HttpStatus::Ok();
                break;
            case SystemControlMutationOutcome::Accepted:
                status = lumalink::http::core::HttpStatus::Accepted();
                break;
            case SystemControlMutationOutcome::InvalidRequest:
                status = lumalink::http::core::HttpStatus::Forbidden();
                break;
            case SystemControlMutationOutcome::Conflict:
                status = lumalink::http::core::HttpStatus::Conflict();
                break;
        }

        SystemControlMutationResult response = result;
        return jsonResponse<SystemControlMutationResult, SystemControlMutationResultSpec>(status, response);
    }

    const SystemControlService& service_;
};

} // namespace lumalink

namespace lumalink::json::traits
{

template <> struct enum_strings<lumalink::SystemRequestAction>
{
    static constexpr std::array<enum_mapping_entry<lumalink::SystemRequestAction>, 3> values{
        {{"brightness", lumalink::SystemRequestAction::SetGlobalLightBrightness},
         {"shutdown", lumalink::SystemRequestAction::Shutdown},
         {"reboot", lumalink::SystemRequestAction::Reboot}}};
};

} // namespace lumalink::json::traits
