#pragma once
#include "render/effects/EnumParserHelper.h"
#include <cstdint>
namespace PicoLED::Render::EffectsHelper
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

[[nodiscard]] inline Waveform parseWaveform(const std::string_view value)
{
    static constexpr std::pair<std::string_view, Waveform> mapping[] = {
        {WaveformSine, Waveform::Sine},   {WaveformTriangle, Waveform::Triangle},         {WaveformSaw, Waveform::Saw},
        {WaveformPulse, Waveform::Pulse}, {WaveformEasedBreathe, Waveform::EasedBreathe},
    };

    return parseEnumValue<Waveform>(value, mapping, Waveform::Sine);
}

} // namespace PicoLED::Render::EffectsHelper
