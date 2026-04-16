#pragma once

#include <cstdint>
#include <string_view>
#include <utility>

#include <LumaLinkJson.h>

namespace lumalink::render::effects_helper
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

inline constexpr std::pair<std::string_view, Waveform> WaveformMapping[] = {
    {WaveformSine, Waveform::Sine},
    {WaveformTriangle, Waveform::Triangle},
    {WaveformSaw, Waveform::Saw},
    {WaveformPulse, Waveform::Pulse},
    {WaveformEasedBreathe, Waveform::EasedBreathe},
};

struct WaveformCodec: lumalink::json::enum_codec<WaveformCodec, Waveform>
{
       static constexpr std::array<json::traits::enum_mapping_entry<Waveform>, 5> values{{
        {"sine",    Waveform::Sine},
        {"triangle",   Waveform::Triangle},
        {"saw", Waveform::Saw},
        {"pulse", Waveform::Pulse},
        {"eased_breathe", Waveform::EasedBreathe}
    }};
};
using WaveformSpec = json::spec::enum_string<WaveformCodec>;

} // namespace lumalink::render::effects_helper