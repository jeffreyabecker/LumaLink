#pragma once

#include <LumaLinkJson.h>

#include <algorithm>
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
#include "modules/effects_core/firmware/effects/SampleOptionsSpec.h"
#include "modules/effects_core/firmware/effects/TravelMode.h"

namespace lumalink::render
{

struct WipeTravelEffectSettingsPublic
{
    float travelDurationSeconds;
    float edgeSoftness;
    effects_helper::BackgroundMode backgroundMode;
    effects_helper::TravelMode travelMode;
    lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions;
    bool scalePalette;
    uint32_t paletteStep;
};

struct WipeTravelEffectSettingsNormalized
{
    effects_helper::rendering_rate_t travelRate;
    uint16_t edgeSoftness;
    effects_helper::BackgroundMode backgroundMode;
    effects_helper::TravelMode travelMode;
    lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions;
    bool scalePalette;
    uint32_t paletteStep;
};

using WipeTravelEffectSettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"travelDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"edgeSoftness", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"travelMode", effects_helper::TravelModeSpec>,
    lumalink::json::spec::field<"samplingOptions", lumalink::effect::SampleOptionsSpec>,
    lumalink::json::spec::field<"scalePalette", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using WipeTravelEffectSettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::passthrough<effects_helper::TravelMode>,
    lumalink::effect::normalization::passthrough<lw::colors::palettes::PaletteSampleOptions<lw::Color>>,
    lumalink::effect::normalization::passthrough<bool>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

// Shared travelling seam effect used by wipe-like motion families.
//
// The effect samples the active palette as the foreground field and blends
// toward a configurable background field after the travelling seam.
class WipeTravelEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x5452464Cu;
    static constexpr float DefaultTravelDurationSeconds = 2.0f;

    using BackgroundMode = effects_helper::BackgroundMode;
    using TravelMode = effects_helper::TravelMode;

    WipeTravelEffect() = default;

     uint32_t typeCode() const override { return SyncTypeCode; }

     uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return effects_helper::computeRateBasedScheduleHint(settings_.travelRate);
    }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        settings_ = parameterSettingsApplicator_.apply(parameters, context, settings_);
    }

    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        palette.update(settings_.paletteStep);

        if (pixels.size() == 0U)
        {
            return;
        }

        const auto options = effects_helper::samplingOptionsForRender(settings_, pixels.size());
        auto sampler = WipeTravelSampler(palette, pixels.size(), timingContext, settings_, options);
        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
    }

  private:
    struct WipeTravelSettings
    {
        effects_helper::rendering_rate_t travelRate = effects_helper::rateFromCycleDurationSeconds(DefaultTravelDurationSeconds);
        uint16_t edgeSoftness = 0U;
        BackgroundMode backgroundMode = BackgroundMode::Black;
        TravelMode travelMode = TravelMode::OneWayReset;
        lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions = effects_helper::makeDefaultSampleOptions();
        bool scalePalette = false;
        uint32_t paletteStep = effects_helper::DefaultPaletteStep;
    };

    class WipeTravelSettingsApplicator : public effects_helper::DynamicSettingsApplicator<WipeTravelSettings>
    {
      public:
        WipeTravelSettingsApplicator()
            : effects_helper::DynamicSettingsApplicator<WipeTravelSettings>(makeApplicators())
        {
        }

      private:
         static effects_helper::ParameterApplicatorMap<WipeTravelSettings> makeApplicators()
        {
            return effects_helper::ParameterApplicatorBuilder<WipeTravelSettings>()
                .addCycleDurationValue(effects_helper::TravelRateParameterId,
                                       [](WipeTravelSettings& settings, const effects_helper::rendering_rate_t value)
                                       { settings.travelRate = value; })
                .addUnitIntervalValue(effects_helper::EdgeSoftnessParameterId,
                                      [](WipeTravelSettings& settings, const uint16_t value)
                                      { settings.edgeSoftness = value; })
                .addEnumValue(effects_helper::BackgroundModeParameterId,
                              std::span<const std::pair<std::string_view, effects_helper::BackgroundMode>>(
                                  effects_helper::BackgroundModeMapping),
                              effects_helper::BackgroundMode::Fill,
                              [](WipeTravelSettings& settings, const effects_helper::BackgroundMode value)
                              { settings.backgroundMode = value; })
                .addEnumValue(effects_helper::TravelModeParameterId,
                              std::span<const std::pair<std::string_view, effects_helper::TravelMode>>(
                                  effects_helper::TravelModeMapping),
                              effects_helper::TravelMode::OneWayReset,
                              [](WipeTravelSettings& settings, const effects_helper::TravelMode value)
                              { settings.travelMode = value; })
                .addEnumValue(effects_helper::WrapModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::WrapMode>>(
                                  effects_helper::WrapModeMapping),
                              lw::colors::palettes::WrapMode::Circular,
                              [](WipeTravelSettings& settings, const lw::colors::palettes::WrapMode value)
                              { settings.samplingOptions.wrapMode = value; })
                .addEnumValue(effects_helper::BlendModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::BlendMode>>(
                                  effects_helper::BlendModeMapping),
                              lw::colors::palettes::BlendMode::Linear,
                              [](WipeTravelSettings& settings, const lw::colors::palettes::BlendMode value)
                              { settings.samplingOptions.blendMode = value; })
                .addBoolValue(effects_helper::ScalePaletteParameterId,
                              [](WipeTravelSettings& settings, const bool value) { settings.scalePalette = value; })
                .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                          [](WipeTravelSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    class WipeTravelSampler
    {
      public:
        WipeTravelSampler(RuntimePaletteInterface& palette, const size_t pixelCount,
                                                    const EffectRenderingContext& timingContext, const WipeTravelSettings& settings,
                          const lw::colors::palettes::PaletteSampleOptions<lw::Color>& options)
            : foreground_(palette, options, 0), background_(palette, settings.backgroundMode, options, 0),
              pixelCount_(pixelCount),
              seamPosition_(effects_helper::computeTickTravelBlendState(timingContext, settings.travelRate,
                                                                       settings.travelMode == TravelMode::BounceRefill)
                                .seamPosition),
              halfSoftness_(static_cast<uint16_t>(settings.edgeSoftness >> 1U))
        {
        }

         lw::Color operator()(const size_t paletteIndex) const
        {
            const lw::Color foreground = foreground_(paletteIndex);
            const lw::Color background = background_(paletteIndex);
            // Blend amount represents how far past the seam this pixel is, so
            // 0 keeps the foreground and 1 fully switches to the background.
            return blendColor(foreground, background, computeBlendAmount(computePixelPosition(paletteIndex)));
        }

      private:
         uint16_t computePixelPosition(const size_t paletteIndex) const
        {
            if (pixelCount_ <= 1U)
            {
                return 0U;
            }

            return effects_helper::scaleClosedRatioToU16(static_cast<uint32_t>(paletteIndex),
                                                        static_cast<uint32_t>(pixelCount_ - 1U));
        }

         uint16_t computeBlendAmount(const uint16_t pixelPosition) const
        {
            if (seamPosition_ >= 65535U)
            {
                return 0U;
            }

            if (halfSoftness_ == 0U)
            {
                return pixelPosition >= seamPosition_ ? 65535U : 0U;
            }

            const uint16_t lowerBound =
                seamPosition_ > halfSoftness_ ? static_cast<uint16_t>(seamPosition_ - halfSoftness_) : 0U;
            const uint16_t upperBound = static_cast<uint16_t>(std::min<uint32_t>(
                65535U, static_cast<uint32_t>(seamPosition_) + static_cast<uint32_t>(halfSoftness_)));

            if (pixelPosition <= lowerBound)
            {
                return 0U;
            }

            if (pixelPosition >= upperBound)
            {
                return 65535U;
            }

            if (upperBound <= lowerBound)
            {
                return pixelPosition >= seamPosition_ ? 65535U : 0U;
            }

            const uint16_t normalized = effects_helper::scaleRatioToU16(
                static_cast<uint32_t>(pixelPosition - lowerBound), static_cast<uint32_t>(upperBound - lowerBound));
            return effects_helper::smoothstepUnitU16(normalized);
        }

         static lw::Color blendColor(const lw::Color& foreground, const lw::Color& background,
                                                  const uint16_t progress)
        {
            return lw::Color{
                effects_helper::interpolateUnitU16(foreground['R'], background['R'], progress),
                effects_helper::interpolateUnitU16(foreground['G'], background['G'], progress),
                effects_helper::interpolateUnitU16(foreground['B'], background['B'], progress),
                effects_helper::interpolateUnitU16(foreground['C'], background['C'], progress),
                effects_helper::interpolateUnitU16(foreground['W'], background['W'], progress),
            };
        }

        const lw::colors::palettes::SinglePaletteSampler<lw::Color> foreground_;
        const effects_helper::BackgroundColorSampler background_;
        size_t pixelCount_ = 0U;
        // Closed unit interval in 0..65535 for seam position along the segment.
        uint16_t seamPosition_ = 65535U;
        // Closed unit interval in 0..65535 for half of the configured seam softness.
        uint16_t halfSoftness_ = 0U;
    };

    WipeTravelSettingsApplicator parameterSettingsApplicator_{};
    WipeTravelSettings settings_{};
};

} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::WipeTravelEffectSettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::WipeTravelEffectSettingsPublic::travelDurationSeconds,
        &lumalink::render::WipeTravelEffectSettingsPublic::edgeSoftness,
        &lumalink::render::WipeTravelEffectSettingsPublic::backgroundMode,
        &lumalink::render::WipeTravelEffectSettingsPublic::travelMode,
        &lumalink::render::WipeTravelEffectSettingsPublic::samplingOptions,
        &lumalink::render::WipeTravelEffectSettingsPublic::scalePalette,
        &lumalink::render::WipeTravelEffectSettingsPublic::paletteStep);
};