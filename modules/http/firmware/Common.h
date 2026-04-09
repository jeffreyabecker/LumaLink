#pragma once

#include <string>
#include <string_view>

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

namespace lumalink::module::http
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using RouteParameters = lumalink::http::handlers::RouteParameters;
using HandlerResult = lumalink::http::handlers::HandlerResult;

static constexpr uint32_t ApiSchemaVersion = 1;

[[nodiscard]] HandlerResult jsonResponse(lumalink::http::core::HttpStatus status, JsonDocument&& body);
[[nodiscard]] HandlerResult problemResponse(lumalink::http::core::HttpStatus status, std::string code,
                                            std::string message);
[[nodiscard]] HandlerResult internalServerErrorResponse(std::string message = "An internal server error occurred");
[[nodiscard]] HandlerResult parserErrorResponse(const lumalink::json::error& error);
[[nodiscard]] HandlerResult acceptedResponse();
[[nodiscard]] HandlerResult mutationResponse(std::string_view outcome);
using ProblemResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"code", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"message", lumalink::json::spec::string<>>>;

using AcceptedOutcomeSpec = lumalink::json::spec::string<>;

using MutationOutcomeSpec = lumalink::json::spec::string<>;

using ScalarValueSpec = lumalink::json::spec::any<>;

template <typename TValue, typename TValueSpec>
HandlerResult jsonResponse(lumalink::http::core::HttpStatus status, const TValue& value)
{
    JsonDocument response;
    const auto encoded = lumalink::json::serialize<TValueSpec>(value, response);
    if (!encoded.has_value())
    {
        return internalServerErrorResponse("Failed to serialize response body");
    }

    return jsonResponse(status, std::move(response));
}

} // namespace lumalink::module::http