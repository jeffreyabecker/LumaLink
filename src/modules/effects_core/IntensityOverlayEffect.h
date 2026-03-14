#pragma once

#include <algorithm>
#include <cmath>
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
    explicit IntensityOverlayEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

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

        const float intensity = EffectsHelper::computeWaveformLevel(
            frameNumber, settings_.cycleTimeMs, settings_.waveform, settings_.minimumLevel, settings_.maximumLevel);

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
        float minimumLevel = 0.20f;
        float maximumLevel = 1.0f;
        Waveform waveform = Waveform::Sine;
    };

    [[nodiscard]] static Color scaleColor(const Color& color, const float intensity)
    {
        return Color{
            scaleComponent(color['R'], intensity), scaleComponent(color['G'], intensity),
            scaleComponent(color['B'], intensity), scaleComponent(color['C'], intensity),
            scaleComponent(color['W'], intensity),
        };
    }

    [[nodiscard]] static Color::ComponentType scaleComponent(const Color::ComponentType component,
                                                             const float intensity)
    {
        const float scaled =
            std::clamp(static_cast<float>(component) * intensity, 0.0f, static_cast<float>(Color::MaxComponent));
        return static_cast<Color::ComponentType>(std::lround(scaled));
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render