#pragma once
// Included inside lumalink::render::effects_helper namespace by EffectsHelper.h
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"
#include "render/effects/BackgroundMode.h"
namespace lumalink::render::effects_helper
{

class BackgroundColorSampler
{
  public:
    BackgroundColorSampler(const lw::colors::palettes::IPalette<lw::Color>& palette,
                           const BackgroundMode backgroundMode,
                           lw::colors::palettes::PaletteSampleOptions<lw::Color> options,
                           const size_t paletteFillOffset = 0)
        : palette_(palette), backgroundMode_(backgroundMode), backgroundColor_{}, options_(options),
          paletteFillOffset_(paletteFillOffset)
    {
        if (backgroundMode_ != BackgroundMode::Fill && backgroundMode_ != BackgroundMode::FillComplimentary)
        {
            backgroundColor_ = computeFixedBackgroundColor();
        }
    }

    [[nodiscard]] lw::Color operator()(const size_t paletteIndex) const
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
    [[nodiscard]] lw::Color computeFixedBackgroundColor() const
    {
        switch (backgroundMode_)
        {
            case BackgroundMode::White:
                return lw::Color{lw::Color::MaxComponent, lw::Color::MaxComponent, lw::Color::MaxComponent, 0, 0};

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

    [[nodiscard]] lw::Color sampleFillColor(const size_t paletteIndex) const
    {
        return lw::colors::palettes::samplePaletteAt<lw::Color>(palette_.stops(), paletteFillOffset_ + paletteIndex,
                                                                options_);
    }

    [[nodiscard]] lw::Color computeExtremeStopColor(const bool preferBrightest) const
    {
        const auto stops = palette_.stops();
        if (stops.empty())
        {
            return {};
        }

        lw::Color selected = stops.front().color;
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

    [[nodiscard]] lw::Color computeAverageStopColor() const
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
        return lw::Color{static_cast<lw::Color::ComponentType>(red / count),
                         static_cast<lw::Color::ComponentType>(green / count),
                         static_cast<lw::Color::ComponentType>(blue / count),
                         static_cast<lw::Color::ComponentType>(coolWhite / count),
                         static_cast<lw::Color::ComponentType>(warmWhite / count)};
    }

    [[nodiscard]] static lw::Color invertColor(const lw::Color& color)
    {
        return lw::Color{static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['R']),
                         static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['G']),
                         static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['B']),
                         static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['C']),
                         static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['W'])};
    }

    const lw::colors::palettes::IPalette<lw::Color>& palette_;
    BackgroundMode backgroundMode_ = BackgroundMode::Black;
    lw::Color backgroundColor_{};
    lw::colors::palettes::PaletteSampleOptions<lw::Color> options_{};
    size_t paletteFillOffset_ = 0;
};
} // namespace lumalink::render::effects_helper