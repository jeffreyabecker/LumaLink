#include "modules/http/firmware/HttpCommonSerialization.h"

#include "modules/http/firmware/HttpFoundationJsonSpecs.h"
#include "kernel/EffectRegistrationJsonSpecs.h"

namespace lumalink::http_common_serialization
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
    const auto encoded = lumalink::json::serialize<http_foundation_json::ProblemResponseSpec>(problem, response);
    if (!encoded.has_value())
    {
        return {};
    }

    return jsonResponse(status, std::move(response));
}

lumalink::http::handlers::HandlerResult acceptedResponse()
{
    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_foundation_json::AcceptedOutcomeSpec>(std::string("accepted"), response);
    if (!encoded.has_value())
    {
        return {};
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Accepted(), std::move(response));
}

lumalink::http::handlers::HandlerResult mutationResponse(std::string_view outcome)
{
    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_foundation_json::MutationOutcomeSpec>(std::string(outcome), response);
    if (!encoded.has_value())
    {
        return {};
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

void writeEffectParameterDescriptor(JsonObject json, const render::EffectParameterDescriptor& parameter)
{
    JsonDocument document;
    const auto encoded = lumalink::json::serialize<render::EffectParameterDescriptorSpec>(parameter, document);
    if (encoded.has_value())
    {
        json.set(document.as<JsonVariantConst>());
    }
}

} // namespace lumalink::http_common_serialization