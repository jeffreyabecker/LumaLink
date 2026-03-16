#pragma once

#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

namespace SerialControl
{

struct GetSerialControlDiscoveryQuery
{
    static constexpr std::string_view TypeKey = "query.serial.control.discovery";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetSerialControlDiscoveryQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetSerialControlDiscoveryQuery{};
    }
};

} // namespace SerialControl

} // namespace PicoLED