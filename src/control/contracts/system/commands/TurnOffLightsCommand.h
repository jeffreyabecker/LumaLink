#pragma once

#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

struct TurnOffLightsCommand
{
    static constexpr std::string_view TypeKey = "command.system.lights.off";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","properties":{},"additionalProperties":false})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        for (JsonPairConst entry : json)
        {
            (void)entry;
            return JsonValidationResult::failure("CTL_PAYLOAD_INVALID",
                                                 "Turn-off-lights command does not accept payload fields");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static TurnOffLightsCommand fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return TurnOffLightsCommand{};
    }
};

} // namespace PicoLED