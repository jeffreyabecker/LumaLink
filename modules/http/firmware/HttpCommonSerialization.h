#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "kernel/EffectRegistration.h"
#include "platform/IHttpServer.h"

namespace PicoLED::HttpCommonSerialization
{

static constexpr uint32_t HttpApiSchemaVersion = 1;

[[nodiscard]] lumalink::http::handlers::HandlerResult jsonResponse(lumalink::http::core::HttpStatus status,
                                                             JsonDocument&& body);
[[nodiscard]] lumalink::http::handlers::HandlerResult problemResponse(lumalink::http::core::HttpStatus status, std::string code,
                                                                std::string message);
[[nodiscard]] lumalink::http::handlers::HandlerResult
acceptedResponse(std::optional<uint32_t> stateVersion = std::nullopt,
                 std::optional<uint32_t> previousStateVersion = std::nullopt);

void writeEffectParameterDescriptor(JsonObject json, const Render::EffectParameterDescriptor& parameter);

} // namespace PicoLED::HttpCommonSerialization