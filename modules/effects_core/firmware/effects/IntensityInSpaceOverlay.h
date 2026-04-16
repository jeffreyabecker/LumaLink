#pragma once

#include <LumaLinkJson.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "render/BaseEffect.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"
#include "modules/effects_core/firmware/effects/Waveform.h"
#include "modules/effects_core/firmware/effects/WaveformEngine.h"

namespace lumalink::render
{

struct IntensityInSpaceOverlaySettingsPublic
{
    float driftDurationSeconds;
    float phaseOffsetFraction;
    float phaseSkew;
    float minimumLevel;
    float maximumLevel;
    effects_helper::Waveform waveform;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

struct IntensityInSpaceOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t driftRate;
    uint16_t phaseOffsetFraction;
    uint16_t phaseSkew;
    uint16_t minimumLevel;
    uint16_t maximumLevel;
    effects_helper::Waveform waveform;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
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

class IntensityInSpaceOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x4949534Fu;
    static constexpr float DefaultDriftDurationSeconds = 8.0f;

    IntensityInSpaceOverlay() = default;

     uint32_t typeCode() const override { return SyncTypeCode; }

     uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return effects_helper::computeRateBasedScheduleHint(settings_.driftRate);
    }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        settings_ = parameterSettingsApplicator_.apply(parameters, context, settings_);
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
        ProgressSampler(const waveform_engine::Settings& settings, const effects_helper::rendering_rate_t driftRate,
                        const std::size_t pixelCount, const EffectRenderingContext& timingContext)
            : sampler_(makeSpatialWaveformSettings(settings)), pixelCount_(pixelCount),
              animatedPhase_(computeAnimatedPhase(timingContext, driftRate))
        {
        }

         waveform_engine::waveform_value_t operator()(const size_t index) const
        {
            return sampler_(static_cast<size_t>(static_cast<waveform_engine::waveform_value_t>(
                computeSpatialPhase(index, pixelCount_) + animatedPhase_)));
        }

      private:
         static waveform_engine::Settings
        makeSpatialWaveformSettings(const waveform_engine::Settings& settings)
        {
            return settings;
        }

         static waveform_engine::waveform_value_t
        computeAnimatedPhase(const EffectRenderingContext& timingContext,
                             const effects_helper::rendering_rate_t driftRate)
        {
            return driftRate == 0 ? 0U : effects_helper::computeTickCyclePhaseU16(timingContext, driftRate);
        }

        waveform_engine::WaveFormSampler sampler_;
        std::size_t pixelCount_ = 0U;
        waveform_engine::waveform_value_t animatedPhase_ = 0U;
    };

    struct IntensityInSpaceSettings
    {
        effects_helper::rendering_rate_t driftRate = effects_helper::rateFromCycleDurationSeconds(DefaultDriftDurationSeconds);
        waveform_engine::waveform_value_t phaseOffsetFraction = 0U;
        waveform_engine::waveform_value_t phaseSkew = waveform_engine::SymmetricPhaseSkewValue;
        waveform_engine::waveform_value_t minimumLevel = 13107U;
        waveform_engine::waveform_value_t maximumLevel = waveform_engine::UnitIntervalMax;
        waveform_engine::Waveform waveform = waveform_engine::Waveform::Sine;
        effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
        uint32_t paletteStep = effects_helper::DefaultPaletteStep;
    };

    class IntensityInSpaceSettingsApplicator : public effects_helper::DynamicSettingsApplicator<IntensityInSpaceSettings>
    {
      public:
        IntensityInSpaceSettingsApplicator()
            : effects_helper::DynamicSettingsApplicator<IntensityInSpaceSettings>(makeApplicators())
        {
        }

      private:
         static effects_helper::ParameterApplicatorMap<IntensityInSpaceSettings> makeApplicators()
        {
            return effects_helper::ParameterApplicatorBuilder<IntensityInSpaceSettings>()
                .addCycleDurationValue(effects_helper::DriftRateParameterId,
                                       [](IntensityInSpaceSettings& settings, const effects_helper::rendering_rate_t value)
                                       { settings.driftRate = value; })
                .addWaveformFractionValue(effects_helper::PhaseOffsetFractionParameterId,
                                          [](IntensityInSpaceSettings& settings, const uint16_t value)
                                          { settings.phaseOffsetFraction = value; })
                .addWaveformSettingsApplicators()
                .addEnumValue(effects_helper::BackgroundModeParameterId,
                              std::span<const std::pair<std::string_view, effects_helper::BackgroundMode>>(
                                  effects_helper::BackgroundModeMapping),
                              effects_helper::BackgroundMode::Fill,
                              [](IntensityInSpaceSettings& settings, const effects_helper::BackgroundMode value)
                              { settings.backgroundMode = value; })
                .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                          [](IntensityInSpaceSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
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

     static waveform_engine::waveform_value_t computeSpatialPhase(const std::size_t index,
                                                                               const std::size_t pixelCount)
    {
        if (pixelCount <= 1U)
        {
            return 0U;
        }

        return effects_helper::scaleRatioToU16(static_cast<uint32_t>(index), static_cast<uint32_t>(pixelCount));
    }

    IntensityInSpaceSettingsApplicator parameterSettingsApplicator_{};
    IntensityInSpaceSettings settings_{};
};

} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::IntensityInSpaceOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::driftDurationSeconds,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::phaseOffsetFraction,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::phaseSkew,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::minimumLevel,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::maximumLevel,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::waveform,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::backgroundMode,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::paletteStep);
};