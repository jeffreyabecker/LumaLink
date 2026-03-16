#pragma once

#include <string>

#include "control/contracts/ControlJsonCodecSupport.h"
#include "util/Json.h"

namespace PicoLED
{

namespace
{

[[nodiscard]] inline JsonValidationResult validateEmptySystemCommandPayload(const JsonObjectConst& json,
                                                                            const char* commandName)
{
    for (JsonPairConst entry : json)
    {
        (void)entry;
        return JsonValidationResult::failure("CTL_PAYLOAD_INVALID",
                                             std::string(commandName) + " does not accept payload fields");
    }

    return JsonValidationResult::success();
}

} // namespace

template <> struct JsonContractTraits<RebootCommand>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{},"additionalProperties":false})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return validateEmptySystemCommandPayload(json, "Reboot command");
    }

    [[nodiscard]] static RebootCommand fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return RebootCommand{};
    }
};

template <> struct JsonContractTraits<TurnOffLightsCommand>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{},"additionalProperties":false})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return validateEmptySystemCommandPayload(json, "Turn-off-lights command");
    }

    [[nodiscard]] static TurnOffLightsCommand fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return TurnOffLightsCommand{};
    }
};

template <> struct JsonContractTraits<GetSystemStateQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return JsonValidationResult::success();
    }

    [[nodiscard]] static GetSystemStateQuery fromJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::parseEmptyQuery<GetSystemStateQuery>(json);
    }
};

template <> struct JsonContractTraits<SystemStateReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","generatedAtMs","powerEnabled"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"generatedAtMs":{"type":"integer"},"powerEnabled":{"type":"boolean"}}})json";

    [[nodiscard]] static SystemStateReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SystemStateReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.generatedAtMs = json["generatedAtMs"] | 0;
        model.powerEnabled = json["powerEnabled"] | true;
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const SystemStateReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        json["generatedAtMs"] = model.generatedAtMs;
        json["powerEnabled"] = model.powerEnabled;
        return document;
    }
};

} // namespace PicoLED