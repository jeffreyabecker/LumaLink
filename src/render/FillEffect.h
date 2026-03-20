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

    FillEffect() = default;

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    [[nodiscard]] uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return EffectsHelper::computeRateBasedScheduleHint(settings_.scrollRate);
    }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        settings_ = EffectsHelper::SettingsApplicator<ParameterSettings>(context).apply(parameters, settings_);
    }

  protected:
    void renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        EffectsHelper::updatePalette(palette, settings_);

        if (pixels.size() == 0)
        {
            return;
        }

        const size_t phaseOffset =
            EffectsHelper::computeTickPalettePhaseIndex(timingContext, settings_.scrollRate, uint16_t{0U});
        (void)lw::colors::palettes::samplePalette(palette, static_cast<size_t>(phaseOffset), pixels,
                                                  EffectsHelper::samplingOptionsForRender(settings_, pixels.size()));
    }

  private:
    struct ParameterSettings
    {
        uint32_t scrollRate = DefaultPhaseRate * EffectsHelper::RateQ5Scale;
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