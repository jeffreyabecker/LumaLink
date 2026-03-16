#pragma once

#include <string>
#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

namespace PaletteControl
{

struct GetPaletteQuery
{
    static constexpr std::string_view TypeKey = "query.palette.get";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["paletteId"],"properties":{"paletteId":{"type":"string"}}})json";

    std::string paletteId;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["paletteId"].is<const char*>())
        {
            return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", "Field 'paletteId' must be a string");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static GetPaletteQuery fromJsonObject(const JsonObjectConst& json)
    {
        GetPaletteQuery query;
        query.paletteId = json["paletteId"] | "";
        return query;
    }
};

} // namespace PaletteControl

} // namespace PicoLED