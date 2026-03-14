#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class IntensityOverlayEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x494F564Cu;

    explicit IntensityOverlayEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);

        if (settings_.minimumLevel > settings_.maximumLevel)
        {
            std::swap(settings_.minimumLevel, settings_.maximumLevel);
        }
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface&, uint32_t frameNumber) override
    {
        if (pixels.size() == 0U)
        {
            return defaultFrameDelayMs();
        }

        const uint16_t intensity = EffectsHelper::computeWaveformLevel(
            frameNumber, settings_.cycleTimeMs, settings_.waveform, settings_.minimumLevel, settings_.maximumLevel,
            settings_.phaseOffsetFraction);

        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            pixels[index] = scaleColor(pixels[index], intensity);
        }

        return defaultFrameDelayMs();
    }

  private:
    using Waveform = EffectsHelper::Waveform;

    struct ParameterSettings
    {
        uint32_t cycleTimeMs = 1000;
        float phaseOffsetFraction = 0.0f;
        float minimumLevel = 0.20f;
        float maximumLevel = 1.0f;
        Waveform waveform = Waveform::Sine;
    };

    [[nodiscard]] static Color scaleColor(const Color& color, const uint16_t intensity)
    {
        return Color{
            scaleComponent(color['R'], intensity), scaleComponent(color['G'], intensity),
            scaleComponent(color['B'], intensity), scaleComponent(color['C'], intensity),
            scaleComponent(color['W'], intensity),
        };
    }

    [[nodiscard]] static Color::ComponentType scaleComponent(const Color::ComponentType component,
                                                             const uint16_t intensity)
    {
        const uint32_t scaled = (static_cast<uint32_t>(component) * static_cast<uint32_t>(intensity) + 32767U) / 65535U;
        return static_cast<Color::ComponentType>(std::min<uint32_t>(scaled, Color::MaxComponent));
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render