#pragma once
#include "render/effects/EnumParserHelper.h"
#include <algorithm>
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

inline constexpr std::pair<std::string_view, Waveform> WaveformMapping[] = {
    {WaveformSine, Waveform::Sine},
    {WaveformTriangle, Waveform::Triangle},
    {WaveformSaw, Waveform::Saw},
    {WaveformPulse, Waveform::Pulse},
    {WaveformEasedBreathe, Waveform::EasedBreathe},
};

[[nodiscard]] inline Waveform parseWaveform(const std::string_view value)
{
    return parseEnumValue<Waveform>(value, std::span<const std::pair<std::string_view, Waveform>>(WaveformMapping),
                                    Waveform::Sine);
}

[[nodiscard]] inline uint16_t sanitizeWaveformFractionU16(const float value)
{
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    return static_cast<uint16_t>((clamped * 65535.0f) + 0.5f);
}

} // namespace PicoLED::Render::EffectsHelper
