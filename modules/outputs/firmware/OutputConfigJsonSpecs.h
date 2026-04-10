#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptorCommon.h"

namespace lumalink::output_config_json
{

struct BuiltinStripOutputDocument
{
    std::optional<std::string> title = std::nullopt;
    std::optional<bool> enabled = std::nullopt;
    std::string type;
    std::string key;
    uint32_t length = 1;
    bool invertedOutput = false;
    std::string colorOrder = "GRB";
    std::string protocolColorModel = "rgb";
    ArduinoOutputTypeDescriptors::Detail::StripTimingSettings timing{};
    bool idleHigh = false;
    std::vector<uint8_t> pins{};
    uint8_t pioUnit = 0;
    std::optional<uint32_t> frequencyKHz = std::nullopt;

    [[nodiscard]] bool operator==(const BuiltinStripOutputDocument& other) const = default;
};

using StripTimingSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"tah", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tal", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbh", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbl", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"rst", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"cad", lumalink::json::spec::integer<>>>;

using BuiltinStripOutputSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"ttl", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"tp", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"len", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"inv", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"ord", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"pcm", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"tim", StripTimingSpec>,
    lumalink::json::spec::field<"idh", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"pins", lumalink::json::spec::array_of<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"pio", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"freq", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

using BuiltinStripConfigBaseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"tp", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"len", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"inv", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"ord", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"pcm", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"tim", StripTimingSpec>,
    lumalink::json::spec::field<"idh", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"pins", lumalink::json::spec::array_of<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"pio", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"freq", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

using OneWireStripConfigSpec = BuiltinStripConfigBaseSpec;
using ClockedStripConfigSpec = BuiltinStripConfigBaseSpec;
using Ws2812xOutputConfigSpec = BuiltinStripConfigBaseSpec;
using Tm1829OutputConfigSpec = BuiltinStripConfigBaseSpec;
using Tm1814OutputConfigSpec = BuiltinStripConfigBaseSpec;
using DotStarOutputConfigSpec = BuiltinStripConfigBaseSpec;
using Lpd8806OutputConfigSpec = BuiltinStripConfigBaseSpec;
using Lpd6803OutputConfigSpec = BuiltinStripConfigBaseSpec;
using Ws2801OutputConfigSpec = BuiltinStripConfigBaseSpec;
using P9813OutputConfigSpec = BuiltinStripConfigBaseSpec;

using OutputConfigUnionSpec = lumalink::json::spec::any<>;

} // namespace lumalink::output_config_json

namespace lumalink::json::traits
{

template <> struct object_fields<lumalink::ArduinoOutputTypeDescriptors::Detail::StripTimingSettings>
{
    static constexpr auto members =
        std::make_tuple(&lumalink::ArduinoOutputTypeDescriptors::Detail::StripTimingSettings::t0hNs,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::StripTimingSettings::t0lNs,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::StripTimingSettings::t1hNs,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::StripTimingSettings::t1lNs,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::StripTimingSettings::resetNs,
                        &lumalink::ArduinoOutputTypeDescriptors::Detail::StripTimingSettings::cadence);
};

template <> struct object_fields<lumalink::output_config_json::BuiltinStripOutputDocument>
{
    static constexpr auto members =
        std::make_tuple(&lumalink::output_config_json::BuiltinStripOutputDocument::title,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::enabled,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::type,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::key,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::length,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::invertedOutput,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::colorOrder,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::protocolColorModel,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::timing,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::idleHigh,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::pins,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::pioUnit,
                        &lumalink::output_config_json::BuiltinStripOutputDocument::frequencyKHz);
};

} // namespace lumalink::json::traits