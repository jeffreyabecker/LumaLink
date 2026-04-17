#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include <LumaLinkJson.h>

namespace lumalink::effects
{
inline constexpr std::string_view WaveformSine = "sine";
inline constexpr std::string_view WaveformTriangle = "triangle";
inline constexpr std::string_view WaveformSaw = "saw";
inline constexpr std::string_view WaveformPulse = "pulse";
inline constexpr std::string_view WaveformEasedBreathe = "eased_breathe";

enum class Waveform : uint8_t
{
    Sine,
    Triangle,
    Saw,
    Pulse,
    EasedBreathe,
};

using WaveformSpec = lumalink::json::spec::enum_string<
    Waveform,
    lumalink::json::spec::enum_values<
        lumalink::json::spec::enum_value<Waveform::Sine, "sine", lumalink::json::schema_meta::title<"Sine">>,
        lumalink::json::spec::enum_value<Waveform::Triangle, "triangle",
                                         lumalink::json::schema_meta::title<"Triangle">>,
        lumalink::json::spec::enum_value<Waveform::Saw, "saw", lumalink::json::schema_meta::title<"Saw">>,
        lumalink::json::spec::enum_value<Waveform::Pulse, "pulse", lumalink::json::schema_meta::title<"Pulse">>,
        lumalink::json::spec::enum_value<Waveform::EasedBreathe, "eased_breathe",
                                         lumalink::json::schema_meta::title<"Eased Breathe">>>>;

} // namespace lumalink::effects