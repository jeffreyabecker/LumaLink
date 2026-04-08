#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <LumaLinkHttp.h>

#include "kernel/EffectRegistration.h"

namespace lumalink::http_common_serialization
{

static constexpr uint32_t HttpApiSchemaVersion = 1;

[[nodiscard]] lumalink::http::handlers::HandlerResult jsonResponse(lumalink::http::core::HttpStatus status,
                                                             JsonDocument&& body);
[[nodiscard]] lumalink::http::handlers::HandlerResult problemResponse(lumalink::http::core::HttpStatus status, std::string code,
                                                                std::string message);
[[nodiscard]] lumalink::http::handlers::HandlerResult
acceptedResponse(std::optional<uint32_t> stateVersion = std::nullopt,
                 std::optional<uint32_t> previousStateVersion = std::nullopt);
[[nodiscard]] lumalink::http::handlers::HandlerResult
mutationResponse(std::string_view outcome, uint32_t stateVersion,
                 std::optional<uint32_t> previousStateVersion = std::nullopt);

void writeEffectParameterDescriptor(JsonObject json, const render::EffectParameterDescriptor& parameter);

} // namespace lumalink::http_common_serialization