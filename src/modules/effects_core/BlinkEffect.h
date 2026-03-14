#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class BlinkEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x424C4E4Bu;

    explicit BlinkEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t frameNumber) override
    {
        palette.update(1);

        if (pixels.size() == 0)
        {
            return defaultFrameDelayMs();
        }

        (void)EffectsHelper::writeEffectSamples<BlinkEffectSampler>(pixels, palette, frameNumber, settings_);
        return defaultFrameDelayMs();
    }

  private:
    using BackgroundMode = EffectsHelper::BackgroundMode;

    struct ParameterSettings
    {
        uint32_t cycleTimeMs = 1000;
        float litFraction = 0.5f;
        BackgroundMode backgroundMode = BackgroundMode::Black;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = {};
        bool scalePalette = false;
    };

    class ForegroundColorSampler
    {
      public:
        ForegroundColorSampler(RuntimePaletteInterface& palette, const uint32_t frameNumber,
                               const ParameterSettings& settings, const size_t accentPaletteIndex,
                               lw::colors::palettes::PaletteSampleOptions<Color> options)
            : accentColor_(lw::colors::palettes::samplePaletteAt<Color>(palette.stops(), accentPaletteIndex, options))
        {
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const { return accentColor_; }

      private:
        Color accentColor_{};
    };

    class BlinkEffectSampler
    {
      public:
        BlinkEffectSampler(RuntimePaletteInterface& palette, const size_t, const uint32_t frameNumber,
                           const ParameterSettings& settings, lw::colors::palettes::PaletteSampleOptions<Color> options)
            : foreground_(palette, frameNumber, settings, computeAccentPaletteIndex(), options),
              background_(palette, settings.backgroundMode, options, computeAccentPaletteIndex()),
              cyclePhase_(computeCyclePhase(frameNumber, settings.cycleTimeMs)),
              litThreshold_(computeLitThreshold(settings.litFraction))
        {
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            if (cyclePhase_ < litThreshold_)
            {
                return foreground_(paletteIndex);
            }

            return background_(paletteIndex);
        }

      private:
        [[nodiscard]] static constexpr size_t computeAccentPaletteIndex() { return 128; }

        [[nodiscard]] static uint16_t computeLitThreshold(const float litFraction)
        {
            const float clamped = std::clamp(litFraction, 0.0f, 1.0f);
            return static_cast<uint16_t>(clamped * 256.0f);
        }

        [[nodiscard]] static uint16_t computeCyclePhase(const uint32_t frameNumber, const uint32_t cycleTimeMs)
        {
            if (cycleTimeMs == 0)
            {
                return 0;
            }

            const float normalizedPhase =
                static_cast<float>(frameNumber % cycleTimeMs) / static_cast<float>(cycleTimeMs);
            return static_cast<uint16_t>(normalizedPhase * 256.0f);
        }

        const ForegroundColorSampler foreground_;
        const EffectsHelper::BackgroundColorSampler background_;
        uint16_t cyclePhase_ = 0;
        uint16_t litThreshold_ = 128;
    };

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render