#pragma once

#include "control/contracts/ControlJsonCodecSupport.h"
#include "util/Json.h"

namespace PicoLED
{

template <> struct JsonContractTraits<ApplySystemStateCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","properties":{"powerEnabled":{"type":"boolean"}},"additionalProperties":false})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        for (JsonPairConst entry : json)
        {
            const std::string_view key = entry.key().c_str();
            if (key != "powerEnabled")
            {
                return JsonValidationResult::failure("CTL_PAYLOAD_INVALID",
                                                     "Unsupported system-state field in request payload");
            }
        }

        if (!json["powerEnabled"].isNull() && !json["powerEnabled"].is<bool>())
        {
            return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", "Field 'powerEnabled' must be a boolean");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static ApplySystemStateCommand fromJsonObject(const JsonObjectConst& json)
    {
        ApplySystemStateCommand command;

        if (!json["powerEnabled"].isNull())
        {
            command.powerEnabled = json["powerEnabled"].as<bool>();
        }

        return command;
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