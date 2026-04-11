#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"

namespace lumalink::fire
{

inline constexpr std::string_view HotspotSourceParameterId = "hotspot_source";
inline constexpr std::string_view HotspotSourceAuto = "auto";
inline constexpr std::string_view HotspotSourceEncodedOnly = "encoded_only";
inline constexpr std::string_view HotspotSourceDerivedOnly = "derived_only";

inline constexpr std::string_view CoolingBiasParameterId = "cooling_bias";
inline constexpr std::string_view FlareIntensityParameterId = "flare_intensity";
inline constexpr std::string_view PhaseRateParameterId = "phase_rate";
inline constexpr std::string_view ReversedParameterId = "reversed";
inline constexpr std::string_view HotspotThresholdParameterId = "hotspot_threshold";
inline constexpr std::string_view PaletteResolutionParameterId = "palette_resolution";

inline constexpr uint8_t DefaultCoolingBias = 55U;
inline constexpr uint8_t DefaultFlareIntensity = 120U;
inline constexpr uint8_t DefaultPhaseRate = 128U;
inline constexpr uint8_t DefaultHotspotThreshold = 176U;

enum class HotspotSourceMode : uint8_t
{
    Auto,
    EncodedOnly,
    DerivedOnly,
};

struct HotspotDecodeResult
{
    uint16_t level = 0U;
    bool foundEncoded = false;
    bool usedDerived = false;
};

[[nodiscard]] inline HotspotSourceMode parseHotspotSourceMode(const std::string_view value)
{
    if (value == HotspotSourceEncodedOnly)
    {
        return HotspotSourceMode::EncodedOnly;
    }

    if (value == HotspotSourceDerivedOnly)
    {
        return HotspotSourceMode::DerivedOnly;
    }

    return HotspotSourceMode::Auto;
}

[[nodiscard]] inline uint8_t sanitizeByteParameter(const int32_t value)
{
    return static_cast<uint8_t>(std::clamp<int32_t>(value, 0, 255));
}

[[nodiscard]] inline uint16_t encodeHotspotLevelFromHeat(const uint8_t heat, const uint8_t threshold)
{
    if (heat <= threshold || threshold >= 255U)
    {
        return 0U;
    }

    return render::effects_helper::scaleClosedRatioToU16(static_cast<uint32_t>(heat - threshold),
                                                        static_cast<uint32_t>(255U - threshold));
}

[[nodiscard]] inline lw::Color writeEncodedHotspot(lw::Color color, const uint16_t hotspot)
{
    color['C'] = static_cast<lw::Color::ComponentType>(hotspot);
    return color;
}

[[nodiscard]] inline bool hasEncodedHotspot(const lw::Color& color)
{
    return color['C'] != 0U;
}

[[nodiscard]] inline uint16_t readEncodedHotspotLevel(const lw::Color& color)
{
    return static_cast<uint16_t>(color['C']);
}

[[nodiscard]] inline uint16_t deriveHotspotLevel(const lw::Color& color)
{
    const uint16_t red = color['R'];
    const uint16_t green = color['G'];
    const uint16_t blue = color['B'];
    const uint16_t brightness = std::max({red, green, blue});
    if (brightness == 0U)
    {
        return 0U;
    }

    const uint32_t warmComposite = static_cast<uint32_t>(red) + static_cast<uint32_t>(green);
    const uint32_t coolPenalty = static_cast<uint32_t>(blue) * 2U;
    if (warmComposite <= coolPenalty)
    {
        return 0U;
    }

    const uint32_t maxWarmComposite = static_cast<uint32_t>(lw::Color::MaxComponent) * 2U;
    const uint16_t warmBias = render::effects_helper::scaleClosedRatioToU16(
        std::min<uint32_t>(warmComposite - coolPenalty, maxWarmComposite), maxWarmComposite);
    return render::effects_helper::scaleUnitU16(brightness, warmBias);
}

[[nodiscard]] inline HotspotDecodeResult resolveHotspot(const lw::Color& color, const HotspotSourceMode mode)
{
    if (mode != HotspotSourceMode::DerivedOnly && hasEncodedHotspot(color))
    {
        return HotspotDecodeResult{
            .level = readEncodedHotspotLevel(color),
            .foundEncoded = true,
            .usedDerived = false,
        };
    }

    if (mode == HotspotSourceMode::EncodedOnly)
    {
        return {};
    }

    return HotspotDecodeResult{
        .level = deriveHotspotLevel(color),
        .foundEncoded = false,
        .usedDerived = true,
    };
}

inline void clearHotspotMetadata(lw::Color& color)
{
    color['C'] = 0U;
}

} // namespace lumalink::fire
