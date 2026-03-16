#pragma once

#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

namespace SerialControl
{

struct GetSerialControlStatusQuery
{
    static constexpr std::string_view TypeKey = "query.serial.control.status";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetSerialControlStatusQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetSerialControlStatusQuery{};
    }
};

} // namespace SerialControl

} // namespace PicoLED