#pragma once
// Included inside PicoLED::Render::EffectsHelper namespace by EffectsHelper.h
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"
#include "render/effects/BackgroundMode.h"
namespace PicoLED::Render::EffectsHelper
{

class BackgroundColorSampler
{
  public:
    BackgroundColorSampler(const lw::colors::palettes::IPalette<Color>& palette, const BackgroundMode backgroundMode,
                           lw::colors::palettes::PaletteSampleOptions<Color> options,
                           const size_t paletteFillOffset = 0)
        : palette_(palette), backgroundMode_(backgroundMode), backgroundColor_{}, options_(options),
          paletteFillOffset_(paletteFillOffset)
    {
        if (backgroundMode_ != BackgroundMode::Fill && backgroundMode_ != BackgroundMode::FillComplimentary)
        {
            backgroundColor_ = computeFixedBackgroundColor();
        }
    }

    [[nodiscard]] Color operator()(const size_t paletteIndex) const
    {
        if (backgroundMode_ == BackgroundMode::Black)
        {
            return {};
        }

        if (backgroundMode_ == BackgroundMode::Fill)
        {
            return sampleFillColor(paletteIndex);
        }

        if (backgroundMode_ == BackgroundMode::FillComplimentary)
        {
            return invertColor(sampleFillColor(paletteIndex));
        }

        if (backgroundMode_ != BackgroundMode::Black)
        {
            return backgroundColor_;
        }

        return {};
    }

  private:
    [[nodiscard]] Color computeFixedBackgroundColor() const
    {
        switch (backgroundMode_)
        {
            case BackgroundMode::White:
                return Color{Color::MaxComponent, Color::MaxComponent, Color::MaxComponent, 0, 0};

            case BackgroundMode::Brightest:
                return computeExtremeStopColor(true);

            case BackgroundMode::Darkest:
                return computeExtremeStopColor(false);

            case BackgroundMode::Average:
                return computeAverageStopColor();

            case BackgroundMode::BrightestComplimentary:
                return invertColor(computeExtremeStopColor(true));

            case BackgroundMode::DarkestComplimentary:
                return invertColor(computeExtremeStopColor(false));

            case BackgroundMode::AverageComplimentary:
                return invertColor(computeAverageStopColor());

            case BackgroundMode::Black:
            case BackgroundMode::Fill:
            case BackgroundMode::FillComplimentary:
            default:
                return {};
        }
    }

    [[nodiscard]] Color sampleFillColor(const size_t paletteIndex) const
    {
        return lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), paletteFillOffset_ + paletteIndex,
                                                            options_);
    }

    [[nodiscard]] Color computeExtremeStopColor(const bool preferBrightest) const
    {
        const auto stops = palette_.stops();
        if (stops.empty())
        {
            return {};
        }

        Color selected = stops.front().color;
        for (const auto& stop : stops)
        {
            if (preferBrightest)
            {
                if (stop.color > selected)
                {
                    selected = stop.color;
                }
            }
            else if (stop.color < selected)
            {
                selected = stop.color;
            }
        }

        return selected;
    }

    [[nodiscard]] Color computeAverageStopColor() const
    {
        const auto stops = palette_.stops();
        if (stops.empty())
        {
            return {};
        }

        uint64_t red = 0;
        uint64_t green = 0;
        uint64_t blue = 0;
        uint64_t coolWhite = 0;
        uint64_t warmWhite = 0;

        for (const auto& stop : stops)
        {
            red += static_cast<uint64_t>(stop.color['R']);
            green += static_cast<uint64_t>(stop.color['G']);
            blue += static_cast<uint64_t>(stop.color['B']);
            coolWhite += static_cast<uint64_t>(stop.color['C']);
            warmWhite += static_cast<uint64_t>(stop.color['W']);
        }

        const uint64_t count = static_cast<uint64_t>(stops.size());
        return Color{static_cast<Color::ComponentType>(red / count), static_cast<Color::ComponentType>(green / count),
                     static_cast<Color::ComponentType>(blue / count),
                     static_cast<Color::ComponentType>(coolWhite / count),
                     static_cast<Color::ComponentType>(warmWhite / count)};
    }

    [[nodiscard]] static Color invertColor(const Color& color)
    {
        return Color{static_cast<Color::ComponentType>(Color::MaxComponent - color['R']),
                     static_cast<Color::ComponentType>(Color::MaxComponent - color['G']),
                     static_cast<Color::ComponentType>(Color::MaxComponent - color['B']),
                     static_cast<Color::ComponentType>(Color::MaxComponent - color['C']),
                     static_cast<Color::ComponentType>(Color::MaxComponent - color['W'])};
    }

    const lw::colors::palettes::IPalette<Color>& palette_;
    BackgroundMode backgroundMode_ = BackgroundMode::Black;
    Color backgroundColor_{};
    lw::colors::palettes::PaletteSampleOptions<Color> options_{};
    size_t paletteFillOffset_ = 0;
};
} // namespace PicoLED::Render::EffectsHelper