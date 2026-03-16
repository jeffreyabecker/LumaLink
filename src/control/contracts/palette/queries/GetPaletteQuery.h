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
        R"json({"type":"object","required":["id"],"properties":{"id":{"type":"string"}}})json";

    std::string paletteId;

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["id"].is<const char*>())
        {
            return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", "Field 'id' must be a string");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static GetPaletteQuery fromJsonObject(const JsonObjectConst& json)
    {
        GetPaletteQuery query;
        query.paletteId = json["id"] | "";
        return query;
    }
};

} // namespace PaletteControl

} // namespace PicoLED