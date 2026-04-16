#pragma once

#include <LumaLinkJson.h>

#include <cstdint>
#include <string_view>
#include <tuple>
#include <utility>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "render/BaseEffect.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"

namespace lumalink::render
{

struct ColorLoopSettingsPublic
{
  float scrollDurationSeconds;
  float phaseOffsetFraction;
  bool scalePalette;
  uint32_t paletteStep;
};

struct ColorLoopSettingsNormalized
{
  effects_helper::rendering_rate_t scrollRate;
  uint16_t phaseOffsetFraction;
  bool scalePalette;
  uint32_t paletteStep;
};

using ColorLoopSettingsPublicSpec = lumalink::json::spec::object<
  lumalink::json::spec::field<"scrollDurationSeconds", lumalink::json::spec::number<>>,
  lumalink::json::spec::field<"phaseOffsetFraction", lumalink::json::spec::number<>>,
  lumalink::json::spec::field<"scalePalette", lumalink::json::spec::boolean<>>,
  lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using ColorLoopSettingsNormalizationSpec = lumalink::effect::normalization::spec<
  lumalink::effect::normalization::rate_from_cycle_duration_seconds,
  lumalink::effect::normalization::unit_interval<float>,
  lumalink::effect::normalization::passthrough<bool>,
  lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct ColorLoopSettings
{
    effects_helper::rendering_rate_t scrollRate = effects_helper::rateFromCycleDurationSeconds(6.0f);
    uint16_t phaseOffsetFraction = 0U;
    bool scalePalette = false;
    uint32_t paletteStep = effects_helper::DefaultPaletteStep;
};



class ColorLoopSettingsApplicator : public effects_helper::DynamicSettingsApplicator<ColorLoopSettings>
{
  public:
    ColorLoopSettingsApplicator() : effects_helper::DynamicSettingsApplicator<ColorLoopSettings>(makeApplicators()) {}

  private:
    static effects_helper::ParameterApplicatorMap<ColorLoopSettings> makeApplicators()
    {
        return effects_helper::ParameterApplicatorBuilder<ColorLoopSettings>()
            .addCycleDurationValue(effects_helper::ScrollRateParameterId,
                                   [](ColorLoopSettings& settings, const effects_helper::rendering_rate_t value)
                                   { settings.scrollRate = value; })
            .addUnitIntervalValue(effects_helper::PhaseOffsetFractionParameterId,
                                  [](ColorLoopSettings& settings, const uint16_t value)
                                  { settings.phaseOffsetFraction = value; })
            .addBoolValue(effects_helper::ScalePaletteParameterId,
                          [](ColorLoopSettings& settings, const bool value) { settings.scalePalette = value; })
            .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                      [](ColorLoopSettings& settings, const uint32_t value)
                                      { settings.paletteStep = value; })
            .build();
    }
};

// Full-field palette scroll effect.
//
// One palette color is sampled for each render pass using the animated phase
// offset, then written across the entire segment so color motion happens in
// time rather than across strip space.
class ColorLoopEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x434C4F4Fu;
    static constexpr float DefaultScrollDurationSeconds = 6.0f;

    ColorLoopEffect() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return effects_helper::computeRateBasedScheduleHint(settings_.scrollRate);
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

        const lw::Color solidColor = sampleSolidColor(palette, timingContext, pixels.size());
        (void)lw::colors::palettes::writeSampleRange(lw::colors::palettes::ConstantSampler<lw::Color>(solidColor),
                                                     pixels);
    }

  private:
    struct ParameterSettings
    {
        // Internal fixed-point rate for one full rotation through palette space.
        // Zero freezes the loop at the current offset.
        effects_helper::rendering_rate_t scrollRate =
            effects_helper::rateFromCycleDurationSeconds(DefaultScrollDurationSeconds);

        // Starting point within the palette expressed as a closed unit
        // interval in 0..65535 across the full palette span.
        uint16_t phaseOffsetFraction = 0U;
        bool scalePalette = false;
        uint32_t paletteStep = effects_helper::DefaultPaletteStep;
    };

    class ColorLoopEffectParameterSettingsApplicator
        : public effects_helper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        ColorLoopEffectParameterSettingsApplicator()
            : effects_helper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        static effects_helper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            return effects_helper::ParameterApplicatorBuilder<ParameterSettings>()
                .addCycleDurationValue(effects_helper::ScrollRateParameterId,
                                       [](ParameterSettings& settings, const effects_helper::rendering_rate_t value)
                                       { settings.scrollRate = value; })
                .addUnitIntervalValue(effects_helper::PhaseOffsetFractionParameterId,
                                      [](ParameterSettings& settings, const uint16_t value)
                                      { settings.phaseOffsetFraction = value; })
                .addBoolValue(effects_helper::ScalePaletteParameterId,
                              [](ParameterSettings& settings, const bool value) { settings.scalePalette = value; })
                .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                          [](ParameterSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    lw::Color sampleSolidColor(RuntimePaletteInterface& palette, const EffectRenderingContext& timingContext,
                               const size_t pixelCount) const
    {
        auto options = effects_helper::makeDefaultSampleOptions();
        options.scaledSampleCount = settings_.scalePalette ? pixelCount : 0U;

        const size_t phaseIndex = effects_helper::computeTickPalettePhaseIndex(timingContext, settings_.scrollRate,
                                                                               settings_.phaseOffsetFraction);
        return lw::colors::palettes::samplePaletteAt<lw::Color>(palette.stops(), phaseIndex, options);
    }

    ColorLoopSettingsApplicator parameterSettingsApplicator_{};
    ColorLoopSettings settings_{};
};

} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::ColorLoopSettingsPublic>
{
  static constexpr auto members = std::make_tuple(
    &lumalink::render::ColorLoopSettingsPublic::scrollDurationSeconds,
    &lumalink::render::ColorLoopSettingsPublic::phaseOffsetFraction,
    &lumalink::render::ColorLoopSettingsPublic::scalePalette,
    &lumalink::render::ColorLoopSettingsPublic::paletteStep);
};