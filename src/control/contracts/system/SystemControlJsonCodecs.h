#pragma once

#include <algorithm>

#include "util/Json.h"

namespace PicoLED
{

template <> struct JsonContractTraits<ApplySystemStateCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","properties":{"powerEnabled":{"type":"boolean"},"brightness":{"type":"integer","minimum":0,"maximum":255}},"additionalProperties":false})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        for (JsonPairConst entry : json)
        {
            const std::string_view key = entry.key().c_str();
            if (key != "powerEnabled" && key != "brightness")
            {
                return JsonValidationResult::failure("CTL_PAYLOAD_INVALID",
                                                     "Unsupported system-state field in request payload");
            }
        }

        if (!json["powerEnabled"].isNull() && !json["powerEnabled"].is<bool>())
        {
            return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", "Field 'powerEnabled' must be a boolean");
        }

        if (!json["brightness"].isNull())
        {
            if (!json["brightness"].is<uint32_t>())
            {
                return JsonValidationResult::failure("CTL_PAYLOAD_INVALID",
                                                     "Field 'brightness' must be an integer between 0 and 255");
            }

            if (json["brightness"].as<uint32_t>() > 255)
            {
                return JsonValidationResult::failure("CTL_PAYLOAD_INVALID",
                                                     "Field 'brightness' must be an integer between 0 and 255");
            }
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

        if (!json["brightness"].isNull())
        {
            command.brightness = json["brightness"].as<uint16_t>();
        }

        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const ApplySystemStateCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        writeOptional(json, "powerEnabled", command.powerEnabled);
        writeOptional(json, "brightness", command.brightness);
        return document;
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
        (void)json;
        return GetSystemStateQuery{};
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const GetSystemStateQuery& query)
    {
        (void)query;
        JsonDocument document;
        document.to<JsonObject>();
        return document;
    }
};

template <> struct JsonContractTraits<SystemStateReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","generatedAtMs","powerEnabled","brightness","renderAppliedStateVersion"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"generatedAtMs":{"type":"integer"},"powerEnabled":{"type":"boolean"},"brightness":{"type":"integer","minimum":0,"maximum":255},"renderAppliedStateVersion":{"type":"integer"}}})json";

    [[nodiscard]] static SystemStateReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SystemStateReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.generatedAtMs = json["generatedAtMs"] | 0;
        model.powerEnabled = json["powerEnabled"] | true;
        model.brightness = static_cast<uint8_t>(std::min<uint32_t>(json["brightness"] | 255, 255));
        model.renderAppliedStateVersion = json["renderAppliedStateVersion"] | 0;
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
        json["brightness"] = model.brightness;
        json["renderAppliedStateVersion"] = model.renderAppliedStateVersion;
        return document;
    }
};

} // namespace PicoLED