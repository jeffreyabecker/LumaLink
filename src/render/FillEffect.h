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
    static constexpr uint32_t SyncTypeCode = 0x46494C4Cu;
    static constexpr uint32_t DefaultPhaseRate = 218; // ≈ 10-second palette cycle at 30 FPS (65536 / 300 ticks)

    explicit FillEffect(const uint32_t defaultScheduleHintTicks = BaseEffect::DefaultScheduleHintTicks)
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
        EffectsHelper::updatePalette(palette, settings_);

        if (pixels.size() == 0)
        {
            return defaultScheduleHintTicks();
        }

        const size_t phaseOffset = EffectsHelper::computeTickPalettePhaseIndex(timingContext, settings_.phaseRate);
        (void)lw::colors::palettes::samplePalette(palette, static_cast<size_t>(phaseOffset), pixels,
                                                  EffectsHelper::samplingOptionsForRender(settings_, pixels.size()));

        return defaultScheduleHintTicks();
    }

  private:
    struct ParameterSettings
    {
        uint32_t phaseRate = DefaultPhaseRate;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = makeDefaultSampleOptions();
        bool scalePalette = false;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeDefaultSampleOptions()
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options;
        options.wrapMode = lw::colors::palettes::WrapMode::Circular;
        options.blendMode = lw::colors::palettes::BlendMode::Linear;
        return options;
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render