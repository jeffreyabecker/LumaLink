#include "modules/http/firmware/Common.h"

namespace lumalink::module::http
{

HandlerResult jsonResponse(HttpStatus status, JsonDocument&& body)
{
    return lumalink::http::handlers::HandlerResult::responseResult(
        lumalink::http::response::JsonResponse::create(status, body));
}

HandlerResult problemResponse(HttpStatus status, std::string code, std::string message)
{
    const ProblemResponse problem{
        .code = std::move(code),
        .message = std::move(message),
    };

    return problemResponse(status, problem);
}

HandlerResult problemResponse(HttpStatus status, const ProblemResponse& problem)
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
        HttpStatus::InternalServerError(), std::string_view{"text/plain"}, std::string(std::move(message))));
}
struct ParserErrorResponse
{
    std::string message;
    lumalink::json::error& error;
};
using ParserErrorResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"message", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"error", lumalink::json::spec::error>>;
HandlerResult parserErrorResponse(const lumalink::json::error& error, std::string_view message)
{
    ParserErrorResponse response{
        .message = std::string(message),
        .error = const_cast<lumalink::json::error&>(error),
    };
    JsonDocument responseDoc;
    const auto result = lumalink::json::serialize<ParserErrorResponseSpec>(response, responseDoc);
    if (!result.has_value())
    {
        return internalServerErrorResponse("Failed to serialize parser error response. Original parse error: " +
                                           std::string(message));
    }
    return jsonResponse(HttpStatus::BadRequest(), std::move(responseDoc));
}

HandlerResult acceptedResponse()
{
    JsonDocument response;
    const auto encoded = lumalink::json::serialize<AcceptedOutcomeSpec>(std::string("accepted"), response);
    if (!encoded.has_value())
    {
        return internalServerErrorResponse("Failed to serialize accepted response");
    }

    return jsonResponse(HttpStatus::Accepted(), std::move(response));
}

HandlerResult mutationResponse(std::string_view outcome)
{
    JsonDocument response;
    const auto encoded = lumalink::json::serialize<MutationOutcomeSpec>(std::string(outcome), response);
    if (!encoded.has_value())
    {
        return internalServerErrorResponse("Failed to serialize mutation response");
    }

    return jsonResponse(HttpStatus::Ok(), std::move(response));
}

} // namespace lumalink::module::http