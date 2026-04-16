#pragma once

#include <LumaLinkJson.h>

#include <cstddef>
#include <cstdint>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"

namespace lumalink::render
{

struct SparkleOverlaySettingsPublic
{
    float churnDurationSeconds = 0.15f;
    float density = 7864.0f / 65535.0f;
    effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
    float backgroundLevel = 0.0f;
    uint32_t paletteStep = effects_helper::DefaultPaletteStep;
};

struct SparkleOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t churnRate = effects_helper::rateFromCycleDurationSeconds(0.15f);
    uint16_t density = 7864U;
    effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
    uint16_t backgroundLevel = 0U;
    uint32_t paletteStep = effects_helper::DefaultPaletteStep;
};

using SparkleOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"churnDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"density", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"backgroundLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using SparkleOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

using SparkleOverlayBase = TypedEffect<SparkleOverlaySettingsPublic, SparkleOverlaySettingsPublicSpec,
                                       SparkleOverlaySettingsNormalized, SparkleOverlaySettingsNormalizationSpec>;

class SparkleOverlay : public SparkleOverlayBase
{
  public:
        using SparkleOverlayBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x53504B4Fu;
    static constexpr float DefaultChurnDurationSeconds = 0.15f;
    static constexpr uint16_t DefaultDensity = 7864U;
    static constexpr uint16_t DefaultBackgroundLevel = 0U;

    SparkleOverlay() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        if (pixels.size() == 0U)
        {
            return;
        }

        palette.update(settings_.paletteStep);

        const auto options = makeSamplingOptions();
        const effects_helper::BackgroundColorSampler backgroundSampler(palette, settings_.backgroundMode, options);
        const uint16_t densityThreshold = settings_.density;
        const uint16_t backgroundLevel = settings_.backgroundLevel;

        if (settings_.churnRate == 0)
        {
            for (size_t index = 0; index < pixels.size(); ++index)
            {
                pixels[index] = scaleColor(backgroundSampler(index), backgroundLevel);
            }

            return;
        }

        const uint32_t sparkleBucket =
            static_cast<uint32_t>(effects_helper::computeRateIncrement(timingContext.tickIndex, settings_.churnRate));

        for (size_t index = 0; index < pixels.size(); ++index)
        {
            if (isSparkActive(index, sparkleBucket, densityThreshold))
            {
                continue;
            }

            pixels[index] = scaleColor(backgroundSampler(index), backgroundLevel);
        }
    }

  private:
    static lw::colors::palettes::PaletteSampleOptions<lw::Color> makeSamplingOptions()
    {
        return effects_helper::makeDefaultSampleOptions();
    }

    static uint32_t hash32(uint32_t value)
    {
        value += 0x9E3779B9u;
        value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
        value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
        return value ^ (value >> 16U);
    }

    static bool isSparkActive(size_t pixelIndex, uint32_t sparkleBucket, uint16_t densityThreshold)
    {
        if (densityThreshold == 0U)
        {
            return false;
        }

        if (densityThreshold == 65535U)
        {
            return true;
        }

        const uint32_t mixed = hash32(static_cast<uint32_t>(pixelIndex) * 0x27D4EB2Du ^ sparkleBucket ^ SyncTypeCode);
        return static_cast<uint16_t>(mixed >> 16U) < densityThreshold;
    }

    static lw::Color scaleColor(const lw::Color& color, uint16_t level)
    {
        return lw::Color{
            effects_helper::scaleUnitU16(color['R'], level), effects_helper::scaleUnitU16(color['G'], level),
            effects_helper::scaleUnitU16(color['B'], level), effects_helper::scaleUnitU16(color['C'], level),
            effects_helper::scaleUnitU16(color['W'], level),
        };
    }
};

} // namespace lumalink::render
