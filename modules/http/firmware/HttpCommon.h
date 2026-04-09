#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

namespace lumalink
{

static constexpr uint32_t HttpApiSchemaVersion = 1;

[[nodiscard]] lumalink::http::handlers::HandlerResult jsonResponse(lumalink::http::core::HttpStatus status,
                                                                   JsonDocument&& body);
[[nodiscard]] lumalink::http::handlers::HandlerResult problemResponse(lumalink::http::core::HttpStatus status,
                                                                      std::string code, std::string message);
[[nodiscard]] lumalink::http::handlers::HandlerResult
internalServerErrorResponse(std::string message = "An internal server error occurred");
[[nodiscard]] lumalink::http::handlers::HandlerResult parserErrorResponse(const lumalink::json::error& error);
[[nodiscard]] lumalink::http::handlers::HandlerResult acceptedResponse();
[[nodiscard]] lumalink::http::handlers::HandlerResult mutationResponse(std::string_view outcome);
using ProblemResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"code", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"message", lumalink::json::spec::string<>>>;

using AcceptedOutcomeSpec = lumalink::json::spec::string<>;

using MutationOutcomeSpec = lumalink::json::spec::string<>;

using ScalarValueSpec = lumalink::json::spec::any<>;

template <typename TValue, typename TValueSpec>
lumalink::http::handlers::HandlerResult jsonResponse(lumalink::http::core::HttpStatus status, TValue& value)
{
    JsonDocument response;
    const auto encoded = lumalink::json::serialize<TValueSpec>(value, response);
    if (!encoded.has_value())
    {
        return internalServerErrorResponse("Failed to serialize response body");
    }

    return jsonResponse(status, std::move(response));
}

} // namespace lumalink