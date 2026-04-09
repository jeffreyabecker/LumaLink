#include "modules/http/firmware/HttpCommon.h"

#include "platform/HttpFoundationTypes.h"

namespace lumalink
{

lumalink::http::handlers::HandlerResult jsonResponse(lumalink::http::core::HttpStatus status, JsonDocument&& body)
{
    return lumalink::http::handlers::HandlerResult::responseResult(
        lumalink::http::response::JsonResponse::create(status, body));
}

lumalink::http::handlers::HandlerResult problemResponse(lumalink::http::core::HttpStatus status, std::string code,
                                                        std::string message)
{
    const http_foundation::ProblemResponse problem{
        .code = std::move(code),
        .message = std::move(message),
    };

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<ProblemResponseSpec>(problem, response);
    if (!encoded.has_value())
    {
        return {};
    }

    return jsonResponse(status, std::move(response));
}

lumalink::http::handlers::HandlerResult internalServerErrorResponse(std::string message)
{
    return lumalink::http::handlers::HandlerResult::responseResult(lumalink::http::response::StringResponse::create(
        lumalink::http::core::HttpStatus::InternalServerError(), std::string_view{"text/plain"},
        std::string(std::move(message))));
}

lumalink::http::handlers::HandlerResult parserErrorResponse(const lumalink::json::error& error)
{
    JsonDocument response;
    const auto result = lumalink::json::serialize<lumalink::json::spec::error>(error, response);
    if (!result.has_value())
    {
        return internalServerErrorResponse("Failed to serialize parser error response");
    }
    return jsonResponse(lumalink::http::core::HttpStatus::BadRequest(), std::move(response));
}

lumalink::http::handlers::HandlerResult acceptedResponse()
{
    JsonDocument response;
    const auto encoded = lumalink::json::serialize<AcceptedOutcomeSpec>(std::string("accepted"), response);
    if (!encoded.has_value())
    {
        return internalServerErrorResponse("Failed to serialize accepted response");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Accepted(), std::move(response));
}

lumalink::http::handlers::HandlerResult mutationResponse(std::string_view outcome)
{
    JsonDocument response;
    const auto encoded = lumalink::json::serialize<MutationOutcomeSpec>(std::string(outcome), response);
    if (!encoded.has_value())
    {
        return internalServerErrorResponse("Failed to serialize mutation response");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

} // namespace lumalink