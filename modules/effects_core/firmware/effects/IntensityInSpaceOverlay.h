#pragma once

#include <LumaLinkJson.h>

#include <cstddef>
#include <cstdint>
#include <tuple>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"
#include "modules/effects_core/firmware/effects/Waveform.h"
#include "modules/effects_core/firmware/effects/WaveformEngine.h"

namespace lumalink::render
{

struct IntensityInSpaceOverlaySettingsPublic
{
    float driftDurationSeconds = 8.0f;
    float phaseOffsetFraction = 0.0f;
    float phaseSkew = waveform_engine::unitIntervalToFloat(waveform_engine::SymmetricPhaseSkewValue);
    float minimumLevel = 13107.0f / 65535.0f;
    float maximumLevel = 1.0f;
    effects_helper::Waveform waveform = effects_helper::Waveform::Sine;
    effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
    uint32_t paletteStep = effects_helper::DefaultPaletteStep;
};

struct IntensityInSpaceOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t driftRate = effects_helper::rateFromCycleDurationSeconds(8.0f);
    uint16_t phaseOffsetFraction = 0U;
    uint16_t phaseSkew = waveform_engine::SymmetricPhaseSkewValue;
    uint16_t minimumLevel = 13107U;
    uint16_t maximumLevel = waveform_engine::UnitIntervalMax;
    effects_helper::Waveform waveform = effects_helper::Waveform::Sine;
    effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
    uint32_t paletteStep = effects_helper::DefaultPaletteStep;
};

using IntensityInSpaceOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"driftDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"phaseOffsetFraction", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"phaseSkew", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"minimumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"maximumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"waveform", effects_helper::WaveformSpec>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using IntensityInSpaceOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::Waveform>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

using IntensityInSpaceOverlayBase = TypedEffect<IntensityInSpaceOverlaySettingsPublic,
                                                IntensityInSpaceOverlaySettingsPublicSpec,
                                                IntensityInSpaceOverlaySettingsNormalized,
                                                IntensityInSpaceOverlaySettingsNormalizationSpec>;

class IntensityInSpaceOverlay : public IntensityInSpaceOverlayBase
{
  public:
    using IntensityInSpaceOverlayBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x4949534Fu;
    static constexpr float DefaultDriftDurationSeconds = 8.0f;

    IntensityInSpaceOverlay() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return effects_helper::computeRateBasedScheduleHint(settings_.driftRate);
    }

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
        const auto sampler =
            lw::colors::palettes::TransitionSampler<lw::Color, effects_helper::PixelViewSampler,
                                                    effects_helper::BackgroundColorSampler, ProgressSampler, uint16_t>(
                effects_helper::PixelViewSampler(pixels),
                effects_helper::BackgroundColorSampler(palette, settings_.backgroundMode, options),
                ProgressSampler(makeWaveformSettings(), settings_.driftRate, pixels.size(), timingContext));

        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
    }

  private:
    class ProgressSampler
    {
      public:
        ProgressSampler(const waveform_engine::Settings& settings, effects_helper::rendering_rate_t driftRate,
                        std::size_t pixelCount, const EffectRenderingContext& timingContext)
            : sampler_(settings), pixelCount_(pixelCount), animatedPhase_(computeAnimatedPhase(timingContext, driftRate))
        {
        }

        waveform_engine::waveform_value_t operator()(size_t index) const
        {
            return sampler_(static_cast<size_t>(static_cast<waveform_engine::waveform_value_t>(
                computeSpatialPhase(index, pixelCount_) + animatedPhase_)));
        }

      private:
        static waveform_engine::waveform_value_t computeAnimatedPhase(const EffectRenderingContext& timingContext,
                                                                      effects_helper::rendering_rate_t driftRate)
        {
            return driftRate == 0 ? 0U : effects_helper::computeTickCyclePhaseU16(timingContext, driftRate);
        }

        waveform_engine::WaveFormSampler sampler_;
        std::size_t pixelCount_ = 0U;
        waveform_engine::waveform_value_t animatedPhase_ = 0U;
    };

    static lw::colors::palettes::PaletteSampleOptions<lw::Color> makeSamplingOptions()
    {
        return effects_helper::makeDefaultSampleOptions();
    }

    waveform_engine::Settings makeWaveformSettings() const
    {
        return waveform_engine::Settings{
            .waveform = settings_.waveform,
            .phaseOffsetFraction = static_cast<uint16_t>(0U - settings_.phaseOffsetFraction),
            .phaseSkew = settings_.phaseSkew,
            .minimumLevel = settings_.minimumLevel,
            .maximumLevel = settings_.maximumLevel,
        };
    }

    static waveform_engine::waveform_value_t computeSpatialPhase(std::size_t index, std::size_t pixelCount)
    {
        if (pixelCount <= 1U)
        {
            return 0U;
        }

        return effects_helper::scaleRatioToU16(static_cast<uint32_t>(index), static_cast<uint32_t>(pixelCount));
    }
};

} // namespace lumalink::render
