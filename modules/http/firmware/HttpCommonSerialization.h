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
[[nodiscard]] lumalink::http::handlers::HandlerResult acceptedResponse();
[[nodiscard]] lumalink::http::handlers::HandlerResult mutationResponse(std::string_view outcome);

void writeEffectParameterDescriptor(JsonObject json, const render::EffectParameterDescriptor& parameter);

} // namespace lumalink::http_common_serialization