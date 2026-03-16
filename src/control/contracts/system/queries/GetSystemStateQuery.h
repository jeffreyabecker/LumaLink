#pragma once

#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

struct GetSystemStateQuery
{
    static constexpr std::string_view TypeKey = "query.system.state";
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
};

} // namespace PicoLED