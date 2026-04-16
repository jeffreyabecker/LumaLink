#pragma once

#include <LumaLinkJson.h>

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

struct IntensityInTimeOverlaySettingsPublic
{
    float cycleDurationSeconds;
    effects_helper::Waveform waveform;
    float phaseOffsetFraction;
    float phaseSkew;
    float minimumLevel;
    float maximumLevel;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

struct IntensityInTimeOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t cycleRate;
    effects_helper::Waveform waveform;
    uint16_t phaseOffsetFraction;
    uint16_t phaseSkew;
    uint16_t minimumLevel;
    uint16_t maximumLevel;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

using IntensityInTimeOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"cycleDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"waveform", effects_helper::WaveformSpec>,
    lumalink::json::spec::field<"phaseOffsetFraction", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"phaseSkew", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"minimumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"maximumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using IntensityInTimeOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::passthrough<effects_helper::Waveform>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

class IntensityInTimeOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x4949544Fu;
    static constexpr float DefaultCycleDurationSeconds = 4.0f;

    IntensityInTimeOverlay() = default;

     uint32_t typeCode() const override { return SyncTypeCode; }

     uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return effects_helper::computeRateBasedScheduleHint(settings_.cycleRate);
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
        const waveform_engine::waveform_value_t progress =
            waveform_engine::computeLevel(timingContext, makeWaveformSettings());
        const auto sampler =
            lw::colors::palettes::TransitionSampler<lw::Color, effects_helper::PixelViewSampler,
                                                    effects_helper::BackgroundColorSampler,
                                                    lw::colors::palettes::ConstantSampler<uint16_t>, uint16_t>(
                effects_helper::PixelViewSampler(pixels),
                effects_helper::BackgroundColorSampler(palette, settings_.backgroundMode, options),
                lw::colors::palettes::ConstantSampler<uint16_t>(progress));

        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
    }

  private:
    struct IntensityInTimeSettings
    {
        effects_helper::rendering_rate_t cycleRate = effects_helper::rateFromCycleDurationSeconds(DefaultCycleDurationSeconds);
        waveform_engine::Waveform waveform = waveform_engine::Waveform::Sine;
        waveform_engine::waveform_value_t phaseOffsetFraction = 0U;
        waveform_engine::waveform_value_t phaseSkew = waveform_engine::SymmetricPhaseSkewValue;
        waveform_engine::waveform_value_t minimumLevel = 0U;
        waveform_engine::waveform_value_t maximumLevel = waveform_engine::UnitIntervalMax;
        effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
        uint32_t paletteStep = effects_helper::DefaultPaletteStep;
    };

    class IntensityInTimeSettingsApplicator : public effects_helper::DynamicSettingsApplicator<IntensityInTimeSettings>
    {
      public:
        IntensityInTimeSettingsApplicator()
            : effects_helper::DynamicSettingsApplicator<IntensityInTimeSettings>(makeApplicators())
        {
        }

      private:
         static effects_helper::ParameterApplicatorMap<IntensityInTimeSettings> makeApplicators()
        {
            return effects_helper::ParameterApplicatorBuilder<IntensityInTimeSettings>()
                .addCycleDurationValue(effects_helper::CycleRateParameterId,
                                       [](IntensityInTimeSettings& settings, const effects_helper::rendering_rate_t value)
                                       { settings.cycleRate = value; })
                .addWaveformFractionValue(effects_helper::PhaseOffsetFractionParameterId,
                                          [](IntensityInTimeSettings& settings, const uint16_t value)
                                          { settings.phaseOffsetFraction = value; })
                .addWaveformSettingsApplicators()
                .addEnumValue(effects_helper::BackgroundModeParameterId,
                              std::span<const std::pair<std::string_view, effects_helper::BackgroundMode>>(
                                  effects_helper::BackgroundModeMapping),
                              effects_helper::BackgroundMode::Fill,
                              [](IntensityInTimeSettings& settings, const effects_helper::BackgroundMode value)
                              { settings.backgroundMode = value; })
                .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                          [](IntensityInTimeSettings& settings, const uint32_t value)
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
            .cycleRate = settings_.cycleRate,
            .waveform = settings_.waveform,
            .phaseOffsetFraction = static_cast<uint16_t>(0U - settings_.phaseOffsetFraction),
            .phaseSkew = settings_.phaseSkew,
            .minimumLevel = settings_.minimumLevel,
            .maximumLevel = settings_.maximumLevel,
        };
    }

    IntensityInTimeSettingsApplicator parameterSettingsApplicator_{};
    IntensityInTimeSettings settings_{};
};

} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::IntensityInTimeOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::cycleDurationSeconds,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::waveform,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::phaseOffsetFraction,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::phaseSkew,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::minimumLevel,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::maximumLevel,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::backgroundMode,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::paletteStep);
};