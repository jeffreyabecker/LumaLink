#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class SparkleOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x53504B4Fu;
    static constexpr uint32_t DefaultSpawnRate = 120;
    static constexpr uint16_t DefaultDensity = 7864U;
    static constexpr uint16_t DefaultBackgroundLevel = 0U;

    explicit SparkleOverlay(const uint32_t defaultScheduleHintTicks = BaseEffect::DefaultScheduleHintTicks)
        : BaseEffect(defaultScheduleHintTicks)
    {
    }

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
                          const EffectTimingContext& timingContext) override
    {
        if (pixels.size() == 0U)
        {
            return defaultScheduleHintTicks();
        }

        EffectsHelper::updatePalette(palette, settings_);

        const auto options = makeSamplingOptions();
        const EffectsHelper::BackgroundColorSampler backgroundSampler(palette, settings_.backgroundMode, options);
        const uint16_t densityThreshold = settings_.density;
        const uint16_t backgroundLevel = settings_.backgroundLevel;

        if (settings_.spawnRate == 0U)
        {
            for (size_t index = 0; index < pixels.size(); ++index)
            {
                pixels[index] = scaleColor(backgroundSampler(index), backgroundLevel);
            }

            return defaultScheduleHintTicks();
        }

        const uint64_t tickPosition = EffectsHelper::computeTickPosition(timingContext);
        const uint32_t sparkleBucket = static_cast<uint32_t>(tickPosition / settings_.spawnRate);

        for (size_t index = 0; index < pixels.size(); ++index)
        {
            if (isSparkActive(index, sparkleBucket, densityThreshold))
            {
                continue;
            }

            pixels[index] = scaleColor(backgroundSampler(index), backgroundLevel);
        }

        return defaultScheduleHintTicks();
    }

  private:
    struct ParameterSettings
    {
        uint32_t spawnRate = DefaultSpawnRate;
        // Closed unit interval threshold in 0..65535 for sparkle occupancy.
        uint16_t density = DefaultDensity;
        EffectsHelper::BackgroundMode backgroundMode = EffectsHelper::BackgroundMode::Black;
        // Closed unit interval in 0..65535 for background brightness scaling.
        uint16_t backgroundLevel = DefaultBackgroundLevel;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeSamplingOptions()
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options;
        options.wrapMode = lw::colors::palettes::WrapMode::Circular;
        options.blendMode = lw::colors::palettes::BlendMode::Linear;
        return options;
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

    [[nodiscard]] static Color scaleColor(const Color& color, const uint16_t level)
    {
        return Color{
            EffectsHelper::scaleUnitU16(color['R'], level), EffectsHelper::scaleUnitU16(color['G'], level),
            EffectsHelper::scaleUnitU16(color['B'], level), EffectsHelper::scaleUnitU16(color['C'], level),
            EffectsHelper::scaleUnitU16(color['W'], level),
        };
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render