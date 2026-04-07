#include "modules/http/firmware/HttpCommonSerialization.h"

namespace LumaLink::HttpCommonSerialization
{

lumalink::http::handlers::HandlerResult jsonResponse(lumalink::http::core::HttpStatus status, JsonDocument&& body)
{
    return lumalink::http::handlers::HandlerResult::responseResult(lumalink::http::response::JsonResponse::create(status, body));
}

lumalink::http::handlers::HandlerResult problemResponse(lumalink::http::core::HttpStatus status, std::string code,
                                                  std::string message)
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["code"] = std::move(code);
    root["message"] = std::move(message);
    return jsonResponse(status, std::move(response));
}

lumalink::http::handlers::HandlerResult acceptedResponse(std::optional<uint32_t> stateVersion,
                                                   std::optional<uint32_t> previousStateVersion)
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["outcome"] = "accepted";
    if (stateVersion.has_value())
    {
        root["stateVersion"] = *stateVersion;
    }

    if (previousStateVersion.has_value())
    {
        root["previousStateVersion"] = *previousStateVersion;
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Accepted(), std::move(response));
}

void writeEffectParameterDescriptor(JsonObject json, const Render::EffectParameterDescriptor& parameter)
{
    json["id"] = parameter.id;
    json["displayName"] = parameter.displayName;
    json["icon"] = parameter.icon;
    json["valueType"] = Render::Detail::effectParameterValueTypeName(parameter.valueType);
    json["controlType"] = Render::Detail::effectParameterControlTypeName(parameter.controlType);
    Render::Detail::writeEffectParameterValue(json["initialValue"], parameter.initialValue);
    Render::Detail::writeEffectNumericValue(json["minValue"], parameter.minValue);
    Render::Detail::writeEffectNumericValue(json["maxValue"], parameter.maxValue);

    JsonArray options = json["options"].to<JsonArray>();
    for (const Render::EffectParameterOption& option : parameter.options)
    {
        JsonObject optionJson = options.add<JsonObject>();
        option.writeJsonObject(optionJson);
    }

    if (parameter.unit.has_value())
    {
        json["unit"] = *parameter.unit;
    }
}

} // namespace LumaLink::HttpCommonSerialization