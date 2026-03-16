#pragma once

#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

struct RebootCommand
{
    static constexpr std::string_view TypeKey = "command.system.reboot";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","properties":{},"additionalProperties":false})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        for (JsonPairConst entry : json)
        {
            (void)entry;
            return JsonValidationResult::failure("CTL_PAYLOAD_INVALID",
                                                 "Reboot command does not accept payload fields");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RebootCommand fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return RebootCommand{};
    }
};

} // namespace PicoLED