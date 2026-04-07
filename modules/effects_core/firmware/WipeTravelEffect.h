#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace LumaLink::Render
{

// Shared travelling seam effect used by wipe-like motion families.
//
// The effect samples the active palette as the foreground field and blends
// toward a configurable background field after the travelling seam.
class WipeTravelEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x5452464Cu;
    static constexpr float DefaultTravelDurationSeconds = 2.0f;

    using BackgroundMode = EffectsHelper::BackgroundMode;
    using TravelMode = EffectsHelper::TravelMode;

    WipeTravelEffect() = default;

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    [[nodiscard]] uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return EffectsHelper::computeRateBasedScheduleHint(settings_.travelRate);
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

        const auto options = EffectsHelper::samplingOptionsForRender(settings_, pixels.size());
        auto sampler = WipeTravelSampler(palette, pixels.size(), timingContext, settings_, options);
        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
    }

  private:
    struct ParameterSettings
    {
        // Internal fixed-point rate controlling seam crossing speed.
        // Sweep-style effects use the same rate for each leg of the out-and-back motion.
        EffectsHelper::rendering_rate_t travelRate =
            EffectsHelper::rateFromCycleDurationSeconds(DefaultTravelDurationSeconds);

        // Width of the blended transition band around the seam. Zero produces a
        // hard edge, larger values soften the handoff between foreground and
        // background. Stored as a closed unit interval in 0..65535 across the
        // full segment width.
        uint16_t edgeSoftness = 0U;

        // Selects the field revealed after the seam passes each pixel.
        BackgroundMode backgroundMode = BackgroundMode::Black;

        // Controls whether the seam resets after crossing the segment or
        // returns in a bounce-refill pass.
        TravelMode travelMode = TravelMode::OneWayReset;
        lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions =
            EffectsHelper::makeDefaultSampleOptions();
        bool scalePalette = false;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    class WipeTravelEffectParameterSettingsApplicator
        : public EffectsHelper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        WipeTravelEffectParameterSettingsApplicator()
            : EffectsHelper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static EffectsHelper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            return EffectsHelper::ParameterApplicatorBuilder<ParameterSettings>()
                .addCycleDurationValue(EffectsHelper::TravelRateParameterId,
                                       [](ParameterSettings& settings, const EffectsHelper::rendering_rate_t value)
                                       { settings.travelRate = value; })
                .addUnitIntervalValue(EffectsHelper::EdgeSoftnessParameterId,
                                      [](ParameterSettings& settings, const uint16_t value)
                                      { settings.edgeSoftness = value; })
                .addEnumValue(EffectsHelper::BackgroundModeParameterId,
                              std::span<const std::pair<std::string_view, EffectsHelper::BackgroundMode>>(
                                  EffectsHelper::BackgroundModeMapping),
                              EffectsHelper::BackgroundMode::Fill,
                              [](ParameterSettings& settings, const EffectsHelper::BackgroundMode value)
                              { settings.backgroundMode = value; })
                .addEnumValue(EffectsHelper::TravelModeParameterId,
                              std::span<const std::pair<std::string_view, EffectsHelper::TravelMode>>(
                                  EffectsHelper::TravelModeMapping),
                              EffectsHelper::TravelMode::OneWayReset,
                              [](ParameterSettings& settings, const EffectsHelper::TravelMode value)
                              { settings.travelMode = value; })
                .addEnumValue(EffectsHelper::WrapModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::WrapMode>>(
                                  EffectsHelper::WrapModeMapping),
                              lw::colors::palettes::WrapMode::Circular,
                              [](ParameterSettings& settings, const lw::colors::palettes::WrapMode value)
                              { settings.samplingOptions.wrapMode = value; })
                .addEnumValue(EffectsHelper::BlendModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::BlendMode>>(
                                  EffectsHelper::BlendModeMapping),
                              lw::colors::palettes::BlendMode::Linear,
                              [](ParameterSettings& settings, const lw::colors::palettes::BlendMode value)
                              { settings.samplingOptions.blendMode = value; })
                .addBoolValue(EffectsHelper::ScalePaletteParameterId,
                              [](ParameterSettings& settings, const bool value) { settings.scalePalette = value; })
                .addParsedValue<uint32_t>(EffectsHelper::PaletteStepParameterId, &EffectsHelper::readPaletteStepValue,
                                          [](ParameterSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    class WipeTravelSampler
    {
      public:
        WipeTravelSampler(RuntimePaletteInterface& palette, const size_t pixelCount,
                          const EffectRenderingContext& timingContext, const ParameterSettings& settings,
                          const lw::colors::palettes::PaletteSampleOptions<lw::Color>& options)
            : foreground_(palette, options, 0), background_(palette, settings.backgroundMode, options, 0),
              pixelCount_(pixelCount),
              seamPosition_(EffectsHelper::computeTickTravelBlendState(timingContext, settings.travelRate,
                                                                       settings.travelMode == TravelMode::BounceRefill)
                                .seamPosition),
              halfSoftness_(static_cast<uint16_t>(settings.edgeSoftness >> 1U))
        {
        }

        [[nodiscard]] lw::Color operator()(const size_t paletteIndex) const
        {
            const lw::Color foreground = foreground_(paletteIndex);
            const lw::Color background = background_(paletteIndex);
            // Blend amount represents how far past the seam this pixel is, so
            // 0 keeps the foreground and 1 fully switches to the background.
            return blendColor(foreground, background, computeBlendAmount(computePixelPosition(paletteIndex)));
        }

      private:
        [[nodiscard]] uint16_t computePixelPosition(const size_t paletteIndex) const
        {
            if (pixelCount_ <= 1U)
            {
                return 0U;
            }

            return EffectsHelper::scaleClosedRatioToU16(static_cast<uint32_t>(paletteIndex),
                                                        static_cast<uint32_t>(pixelCount_ - 1U));
        }

        [[nodiscard]] uint16_t computeBlendAmount(const uint16_t pixelPosition) const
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

            const uint16_t normalized = EffectsHelper::scaleRatioToU16(
                static_cast<uint32_t>(pixelPosition - lowerBound), static_cast<uint32_t>(upperBound - lowerBound));
            return EffectsHelper::smoothstepUnitU16(normalized);
        }

        [[nodiscard]] static lw::Color blendColor(const lw::Color& foreground, const lw::Color& background,
                                                  const uint16_t progress)
        {
            return lw::Color{
                EffectsHelper::interpolateUnitU16(foreground['R'], background['R'], progress),
                EffectsHelper::interpolateUnitU16(foreground['G'], background['G'], progress),
                EffectsHelper::interpolateUnitU16(foreground['B'], background['B'], progress),
                EffectsHelper::interpolateUnitU16(foreground['C'], background['C'], progress),
                EffectsHelper::interpolateUnitU16(foreground['W'], background['W'], progress),
            };
        }

        const lw::colors::palettes::SinglePaletteSampler<lw::Color> foreground_;
        const EffectsHelper::BackgroundColorSampler background_;
        size_t pixelCount_ = 0U;
        // Closed unit interval in 0..65535 for seam position along the segment.
        uint16_t seamPosition_ = 65535U;
        // Closed unit interval in 0..65535 for half of the configured seam softness.
        uint16_t halfSoftness_ = 0U;
    };

    WipeTravelEffectParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace LumaLink::Render