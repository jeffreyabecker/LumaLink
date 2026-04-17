#pragma once

#include <LumaLinkJson.h>

#include <cstdint>
#include <tuple>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundColorSampler.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/PixelViewSampler.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"
#include "modules/effects_core/firmware/effects/Waveform.h"
#include "modules/effects_core/firmware/effects/WaveformEngine.h"

namespace lumalink::effects
{

struct IntensityInTimeOverlaySettingsPublic
{
    float cycleDurationSeconds = 4.0f;
    Waveform waveform = Waveform::Sine;
    float phaseOffsetFraction = 0.0f;
    float phaseSkew = waveform_engine::unitIntervalToFloat(waveform_engine::SymmetricPhaseSkewValue);
    float minimumLevel = 0.0f;
    float maximumLevel = 1.0f;
    BackgroundMode backgroundMode = BackgroundMode::Black;
    uint32_t paletteStep = DefaultPaletteStep;
};

struct IntensityInTimeOverlaySettingsNormalized
{
    rendering_rate_t cycleRate = rateFromCycleDurationSeconds(4.0f);
    Waveform waveform = Waveform::Sine;
    uint16_t phaseOffsetFraction = 0U;
    uint16_t phaseSkew = waveform_engine::SymmetricPhaseSkewValue;
    uint16_t minimumLevel = 0U;
    uint16_t maximumLevel = waveform_engine::UnitIntervalMax;
    BackgroundMode backgroundMode = BackgroundMode::Black;
    uint32_t paletteStep = DefaultPaletteStep;
};

using IntensityInTimeOverlaySettingsPublicSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"cycleDurationSeconds", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"waveform", WaveformSpec>,
                                 lumalink::json::spec::field<"phaseOffsetFraction", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"phaseSkew", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"minimumLevel", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"maximumLevel", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"backgroundMode", BackgroundModeSpec>,
                                 lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using IntensityInTimeOverlaySettingsNormalizationSpec = lumalink::effects::normalization::spec<
    lumalink::effects::normalization::rate_from_cycle_duration_seconds,
    lumalink::effects::normalization::passthrough<Waveform>, lumalink::effects::normalization::unit_interval<float>,
    lumalink::effects::normalization::unit_interval<float>, lumalink::effects::normalization::unit_interval<float>,
    lumalink::effects::normalization::unit_interval<float>,
    lumalink::effects::normalization::passthrough<BackgroundMode>,
    lumalink::effects::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

using IntensityInTimeOverlayBase =
    TypedEffect<IntensityInTimeOverlaySettingsPublic, IntensityInTimeOverlaySettingsPublicSpec,
                IntensityInTimeOverlaySettingsNormalized, IntensityInTimeOverlaySettingsNormalizationSpec>;

class IntensityInTimeOverlay : public IntensityInTimeOverlayBase
{
  public:
    using IntensityInTimeOverlayBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x4949544Fu;
    static constexpr float DefaultCycleDurationSeconds = 4.0f;

    IntensityInTimeOverlay() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    uint32_t computeScheduleHint(const render::EffectRenderingContext&) const override
    {
        return computeRateBasedScheduleHint(settings_.cycleRate);
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const render::EffectRenderingContext& timingContext) override
    {
        if (pixels.size() == 0U)
        {
            return;
        }

        palette.update(settings_.paletteStep);

        const auto options = makeSamplingOptions();
        const waveform_engine::waveform_value_t progress =
            waveform_engine::computeLevel(timingContext, makeWaveformSettings());
        const auto sampler =
            lw::colors::palettes::TransitionSampler<lw::Color, PixelViewSampler, BackgroundColorSampler,
                                                    lw::colors::palettes::ConstantSampler<uint16_t>, uint16_t>(
                PixelViewSampler(pixels), BackgroundColorSampler(palette, settings_.backgroundMode, options),
                lw::colors::palettes::ConstantSampler<uint16_t>(progress));

        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
    }

  private:
    static lw::colors::palettes::PaletteSampleOptions<lw::Color> makeSamplingOptions()
    {
        return makeDefaultSampleOptions();
    }

    waveform_engine::Settings makeWaveformSettings() const
    {
        return waveform_engine::Settings{
            .cycleRate = settings_.cycleRate,
            .waveform = settings_.waveform,
            .phaseOffsetFraction = static_cast<uint16_t>(0U - settings_.phaseOffsetFraction),
            .phaseSkew = settings_.phaseSkew,
            .minimumLevel = settings_.minimumLevel,
            .maximumLevel = settings_.maximumLevel,
        };
    }
};

} // namespace lumalink::effects
