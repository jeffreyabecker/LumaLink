#include "modules/http/firmware/Common.h"

namespace lumalink::module::http
{

HandlerResult jsonResponse(lumalink::http::core::HttpStatus status, JsonDocument&& body)
{
    return lumalink::http::handlers::HandlerResult::responseResult(
        lumalink::http::response::JsonResponse::create(status, body));
}

HandlerResult problemResponse(lumalink::http::core::HttpStatus status, std::string code, std::string message)
{
    const ProblemResponse problem{
        .code = std::move(code),
        .message = std::move(message),
    };

    return problemResponse(status, problem);
}

HandlerResult problemResponse(lumalink::http::core::HttpStatus status, const ProblemResponse& problem)
{

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<ProblemResponseSpec>(problem, response);
    if (!encoded.has_value())
    {
        return {};
    }

    return jsonResponse(status, std::move(response));
}

HandlerResult internalServerErrorResponse(std::string message)
{
    return lumalink::http::handlers::HandlerResult::responseResult(lumalink::http::response::StringResponse::create(
        lumalink::http::core::HttpStatus::InternalServerError(), std::string_view{"text/plain"},
        std::string(std::move(message))));
}

HandlerResult parserErrorResponse(const lumalink::json::error& error)
{
    JsonDocument response;
    const auto result = lumalink::json::serialize<lumalink::json::spec::error>(error, response);
    if (!result.has_value())
    {
        return internalServerErrorResponse("Failed to serialize parser error response");
    }
    return jsonResponse(lumalink::http::core::HttpStatus::BadRequest(), std::move(response));
}

HandlerResult acceptedResponse()
{
    JsonDocument response;
    const auto encoded = lumalink::json::serialize<AcceptedOutcomeSpec>(std::string("accepted"), response);
    if (!encoded.has_value())
    {
        return internalServerErrorResponse("Failed to serialize accepted response");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Accepted(), std::move(response));
}

HandlerResult mutationResponse(std::string_view outcome)
{
    JsonDocument response;
    const auto encoded = lumalink::json::serialize<MutationOutcomeSpec>(std::string(outcome), response);
    if (!encoded.has_value())
    {
        return internalServerErrorResponse("Failed to serialize mutation response");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

} // namespace lumalink::module::http