#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace LumaLink::Render
{

class SparkleOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x53504B4Fu;
    static constexpr float DefaultChurnDurationSeconds = 0.15f;
    static constexpr uint16_t DefaultDensity = 7864U;
    static constexpr uint16_t DefaultBackgroundLevel = 0U;

    SparkleOverlay() = default;

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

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
        const EffectsHelper::BackgroundColorSampler backgroundSampler(palette, settings_.backgroundMode, options);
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
            static_cast<uint32_t>(EffectsHelper::computeRateIncrement(timingContext.tickIndex, settings_.churnRate));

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
    struct ParameterSettings
    {
        EffectsHelper::rendering_rate_t churnRate =
            EffectsHelper::rateFromCycleDurationSeconds(DefaultChurnDurationSeconds);
        // Closed unit interval threshold in 0..65535 for sparkle occupancy.
        uint16_t density = DefaultDensity;
        EffectsHelper::BackgroundMode backgroundMode = EffectsHelper::BackgroundMode::Black;
        // Closed unit interval in 0..65535 for background brightness scaling.
        uint16_t backgroundLevel = DefaultBackgroundLevel;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    class SparkleOverlayParameterSettingsApplicator : public EffectsHelper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        SparkleOverlayParameterSettingsApplicator()
            : EffectsHelper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static EffectsHelper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            return EffectsHelper::ParameterApplicatorBuilder<ParameterSettings>()
                .addCycleDurationValue(EffectsHelper::ChurnRateParameterId,
                                       [](ParameterSettings& settings, const EffectsHelper::rendering_rate_t value)
                                       { settings.churnRate = value; })
                .addUnitIntervalValue(EffectsHelper::DensityParameterId,
                                      [](ParameterSettings& settings, const uint16_t value)
                                      { settings.density = value; })
                .addUnitIntervalValue(EffectsHelper::BackgroundLevelParameterId,
                                      [](ParameterSettings& settings, const uint16_t value)
                                      { settings.backgroundLevel = value; })
                .addEnumValue(EffectsHelper::BackgroundModeParameterId,
                              std::span<const std::pair<std::string_view, EffectsHelper::BackgroundMode>>(
                                  EffectsHelper::BackgroundModeMapping),
                              EffectsHelper::BackgroundMode::Fill,
                              [](ParameterSettings& settings, const EffectsHelper::BackgroundMode value)
                              { settings.backgroundMode = value; })
                .addParsedValue<uint32_t>(EffectsHelper::PaletteStepParameterId, &EffectsHelper::readPaletteStepValue,
                                          [](ParameterSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<lw::Color> makeSamplingOptions()
    {
        return EffectsHelper::makeDefaultSampleOptions();
    }

    [[nodiscard]] static uint32_t hash32(uint32_t value)
    {
        value += 0x9E3779B9u;
        value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
        value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
        return value ^ (value >> 16U);
    }

    [[nodiscard]] static bool isSparkActive(const size_t pixelIndex, const uint32_t sparkleBucket,
                                            const uint16_t densityThreshold)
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

    [[nodiscard]] static lw::Color scaleColor(const lw::Color& color, const uint16_t level)
    {
        return lw::Color{
            EffectsHelper::scaleUnitU16(color['R'], level), EffectsHelper::scaleUnitU16(color['G'], level),
            EffectsHelper::scaleUnitU16(color['B'], level), EffectsHelper::scaleUnitU16(color['C'], level),
            EffectsHelper::scaleUnitU16(color['W'], level),
        };
    }

    SparkleOverlayParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace LumaLink::Render