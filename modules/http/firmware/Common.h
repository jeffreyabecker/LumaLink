#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>
#include <expected>
#include <lumalink/http/routing/HandlerMatcher.h>

namespace lumalink::module::http
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using HttpStatus = lumalink::http::core::HttpStatus;
using RouteParameters = lumalink::http::handlers::RouteParameters;
using HandlerResult = lumalink::http::handlers::HandlerResult;
using WithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
using WithParams = lumalink::http::handlers::GetRequest::Invocation;
using BodyWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;
using BodyWithParams = lumalink::http::handlers::Json::Invocation;
using ParameterizedUri = lumalink::http::routing::ParameterizedUri;
struct ProblemResponse
{
    std::string code;
    std::string message;

    bool operator==(const ProblemResponse& other) const = default;
};

static constexpr uint32_t ApiSchemaVersion = 1;

inline std::string queryValue(const HttpRequestContext& context, const std::string_view key)
{
    const std::optional<std::string> value = context.uriView().queryView().get(std::string(key));
    return value.value_or(std::string{});
}

inline std::expected<std::string, std::pair<HttpStatus, ProblemResponse>> routeParam(const RouteParameters& params,
                                                                                     const std::string_view key)
{
    const auto iterator = params.find(std::string(key));
    if (iterator != params.end())
    {
        return iterator->second;
    }
    else
    {
        const std::string keyString(key);
        return std::unexpected(std::make_pair(
            HttpStatus::BadRequest(),
            ProblemResponse{"route_parameter_not_found", "Route parameter '" + keyString + "' was not found"}));
    }
}

HandlerResult jsonResponse(HttpStatus status, JsonDocument&& body);
HandlerResult problemResponse(HttpStatus status, std::string code, std::string message);
HandlerResult problemResponse(HttpStatus status, const ProblemResponse& problem);
HandlerResult internalServerErrorResponse(std::string message = "An internal server error occurred");
HandlerResult parserErrorResponse(const lumalink::json::error& error,
                                  std::string_view message = "Failed to parse request body");
HandlerResult acceptedResponse();
HandlerResult mutationResponse(std::string_view outcome);
using ProblemResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"code", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"message", lumalink::json::spec::string<>>>;

using AcceptedOutcomeSpec = lumalink::json::spec::string<>;

using MutationOutcomeSpec = lumalink::json::spec::string<>;

using ScalarValueSpec = lumalink::json::spec::any<>;

template <typename TValue, typename TValueSpec> HandlerResult jsonResponse(HttpStatus status, const TValue& value)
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