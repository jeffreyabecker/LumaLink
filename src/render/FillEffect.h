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

class FillEffect : public BaseEffect
{
  public:
    static constexpr uint32_t AnimationTimeScaleMs = 64;
    static constexpr uint32_t SyncTypeCode = 0x46494C4Cu;
    static constexpr uint8_t PalettePhaseMask = 0xFFu;

    explicit FillEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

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

        const uint8_t phaseOffset = computeAnimatedPaletteIndex(frameNumber, settings_.phaseRate);
        (void)lw::colors::palettes::samplePalette(palette, static_cast<size_t>(phaseOffset), pixels,
                                                  EffectsHelper::samplingOptionsForRender(settings_, pixels.size()));

        return defaultFrameDelayMs();
    }

  private:
    struct ParameterSettings
    {
        uint8_t phaseRate = 0;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = makeDefaultSampleOptions();
        bool scalePalette = false;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeDefaultSampleOptions()
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options;
        options.wrapMode = lw::colors::palettes::WrapMode::Circular;
        options.blendMode = lw::colors::palettes::BlendMode::Linear;
        return options;
    }

    [[nodiscard]] static uint8_t computeAnimatedPaletteIndex(const uint32_t frameNumber, const uint8_t rate)
    {
        if (rate == 0)
        {
            return 0;
        }

        const uint64_t scaled = (static_cast<uint64_t>(frameNumber) * static_cast<uint64_t>(rate)) /
                                static_cast<uint64_t>(AnimationTimeScaleMs);
        return static_cast<uint8_t>(scaled & PalettePhaseMask);
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render