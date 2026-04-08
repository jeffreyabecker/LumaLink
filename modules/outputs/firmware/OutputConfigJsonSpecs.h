#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/outputs/firmware/DebugOnlyOutputTypeDescriptor.h"
#include "modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptorCommon.h"

namespace lumalink::output_config_json
{

struct PwmLightChannelsDocument
{
    std::optional<int32_t> r = std::nullopt;
    std::optional<int32_t> g = std::nullopt;
    std::optional<int32_t> b = std::nullopt;
    std::optional<int32_t> w = std::nullopt;
    std::optional<int32_t> c = std::nullopt;

    [[nodiscard]] bool operator==(const PwmLightChannelsDocument& other) const = default;
};

struct PwmLightConfigDocument
{
    std::string driver = "pwm";
    std::string key;
    PwmLightChannelsDocument channels;

    [[nodiscard]] bool operator==(const PwmLightConfigDocument& other) const = default;
};

using StripTimingSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"tah", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tal", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbh", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbl", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"rst", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"cad", lumalink::json::spec::integer<>>>;

using DebugOnlyStripConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"tp", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"len", lumalink::json::spec::integer<>>>;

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

using PwmLightChannelsSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"r", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"g", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"b", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"w", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"c", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

using PwmLightConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"drv", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"chan", PwmLightChannelsSpec>>;

using OutputConfigUnionSpec =
    lumalink::json::spec::one_of<DebugOnlyStripConfigSpec, Ws2812xOutputConfigSpec, Tm1829OutputConfigSpec,
                                 Tm1814OutputConfigSpec, DotStarOutputConfigSpec, Lpd8806OutputConfigSpec,
                                 Lpd6803OutputConfigSpec, Ws2801OutputConfigSpec, P9813OutputConfigSpec,
                                 PwmLightConfigSpec>;

} // namespace lumalink::output_config_json