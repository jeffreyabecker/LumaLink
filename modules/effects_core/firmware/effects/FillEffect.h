#pragma once

#include <LumaLinkJson.h>

#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"
#include "modules/effects_core/firmware/effects/SampleOptionsSpec.h"
#include "render/BaseEffect.h"

namespace lumalink::render
{

struct FillEffectSettingsPublic
{
    float scrollDurationSeconds;
    lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions;
    bool scalePalette;
    uint32_t paletteStep;
};

struct FillEffectSettingsNormalized
{
    effects_helper::rendering_rate_t scrollRate;
    lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions;
    bool scalePalette;
    uint32_t paletteStep;
};

using FillEffectSettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"scrollDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"samplingOptions", lumalink::effect::SampleOptionsSpec>,
    lumalink::json::spec::field<"scalePalette", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using FillEffectSettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::passthrough<lw::colors::palettes::PaletteSampleOptions<lw::Color>>,
    lumalink::effect::normalization::passthrough<bool>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct FillEffectSettings
{
    effects_helper::rendering_rate_t scrollRate = effects_helper::rateFromCycleDurationSeconds(10.0f);
    lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions = effects_helper::makeDefaultSampleOptions();
    bool scalePalette = false;
    uint32_t paletteStep = effects_helper::DefaultPaletteStep;
};

class FillEffectSettingsApplicator : public effects_helper::DynamicSettingsApplicator<FillEffectSettings>
{
  public:
    FillEffectSettingsApplicator()
        : effects_helper::DynamicSettingsApplicator<FillEffectSettings>(makeApplicators())
    {
    }

  private:
    static effects_helper::ParameterApplicatorMap<FillEffectSettings> makeApplicators()
    {
        return effects_helper::ParameterApplicatorBuilder<FillEffectSettings>()
            .addCycleDurationValue(effects_helper::ScrollRateParameterId,
                                   [](FillEffectSettings& settings, const effects_helper::rendering_rate_t value)
                                   { settings.scrollRate = value; })
            .addEnumValue(effects_helper::WrapModeParameterId,
                          std::span<const std::pair<std::string_view, lw::colors::palettes::WrapMode>>(
                              effects_helper::WrapModeMapping),
                          lw::colors::palettes::WrapMode::Circular,
                          [](FillEffectSettings& settings, const lw::colors::palettes::WrapMode value)
                          { settings.samplingOptions.wrapMode = value; })
            .addEnumValue(effects_helper::BlendModeParameterId,
                          std::span<const std::pair<std::string_view, lw::colors::palettes::BlendMode>>(
                              effects_helper::BlendModeMapping),
                          lw::colors::palettes::BlendMode::Linear,
                          [](FillEffectSettings& settings, const lw::colors::palettes::BlendMode value)
                          { settings.samplingOptions.blendMode = value; })
            .addBoolValue(effects_helper::ScalePaletteParameterId,
                          [](FillEffectSettings& settings, const bool value) { settings.scalePalette = value; })
            .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                      [](FillEffectSettings& settings, const uint32_t value)
                                      { settings.paletteStep = value; })
            .build();
    }
};

class FillEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x46494C4Cu;
    static constexpr float DefaultScrollDurationSeconds = 10.0f;

    FillEffect() = default;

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
        const uint32_t paletteStep = settings_.scrollRate.isZero() ? 0U : settings_.paletteStep;
        palette.update(paletteStep);

        if (pixels.size() == 0)
        {
            return;
        }

        const size_t phaseOffset =
            effects_helper::computeTickPalettePhaseIndex(timingContext, settings_.scrollRate, uint16_t{0U});
        (void)lw::colors::palettes::samplePalette(palette, static_cast<size_t>(phaseOffset), pixels,
                                                  effects_helper::samplingOptionsForRender(settings_, pixels.size()));
    }

  private:
    FillEffectSettingsApplicator parameterSettingsApplicator_{};
    FillEffectSettings settings_{};
};

} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::FillEffectSettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::FillEffectSettingsPublic::scrollDurationSeconds,
        &lumalink::render::FillEffectSettingsPublic::samplingOptions,
        &lumalink::render::FillEffectSettingsPublic::scalePalette,
        &lumalink::render::FillEffectSettingsPublic::paletteStep);
};