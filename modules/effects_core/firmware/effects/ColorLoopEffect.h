#pragma once

#include <LumaLinkJson.h>

#include <cstdint>
#include <tuple>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"

namespace lumalink::effects
{

struct ColorLoopSettingsPublic
{
    float scrollDurationSeconds = 6.0f;
    float phaseOffsetFraction = 0.0f;
    bool scalePalette = false;
    uint32_t paletteStep = DefaultPaletteStep;
};

struct ColorLoopSettingsNormalized
{
    rendering_rate_t scrollRate = rateFromCycleDurationSeconds(6.0f);
    uint16_t phaseOffsetFraction = 0U;
    bool scalePalette = false;
    uint32_t paletteStep = DefaultPaletteStep;
};

using ColorLoopSettingsPublicSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"scrollDurationSeconds", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"phaseOffsetFraction", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"scalePalette", lumalink::json::spec::boolean<>>,
                                 lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using ColorLoopSettingsNormalizationSpec = lumalink::effects::normalization::spec<
    lumalink::effects::normalization::rate_from_cycle_duration_seconds,
    lumalink::effects::normalization::unit_interval<float>, lumalink::effects::normalization::passthrough<bool>,
    lumalink::effects::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

using ColorLoopEffectBase = TypedEffect<ColorLoopSettingsPublic, ColorLoopSettingsPublicSpec,
                                        ColorLoopSettingsNormalized, ColorLoopSettingsNormalizationSpec>;

class ColorLoopEffect : public ColorLoopEffectBase
{
  public:
    using ColorLoopEffectBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x434C4F4Fu;
    static constexpr float DefaultScrollDurationSeconds = 6.0f;

    ColorLoopEffect() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    uint32_t computeScheduleHint(const render::EffectRenderingContext&) const override
    {
        return computeRateBasedScheduleHint(settings_.scrollRate);
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const render::EffectRenderingContext& timingContext) override
    {
        if (pixels.size() == 0U)
        {
            return;
        }

        palette.update(settings_.paletteStep);

        const lw::Color solidColor = sampleSolidColor(palette, timingContext, pixels.size());
        (void)lw::colors::palettes::writeSampleRange(lw::colors::palettes::ConstantSampler<lw::Color>(solidColor),
                                                     pixels);
    }

  private:
    lw::Color sampleSolidColor(RuntimePaletteInterface& palette, const render::EffectRenderingContext& timingContext,
                               size_t pixelCount) const
    {
        auto options = makeDefaultSampleOptions();
        options.scaledSampleCount = settings_.scalePalette ? pixelCount : 0U;

        const size_t phaseIndex =
            computeTickPalettePhaseIndex(timingContext, settings_.scrollRate, settings_.phaseOffsetFraction);
        return lw::colors::palettes::samplePaletteAt<lw::Color>(palette.stops(), phaseIndex, options);
    }
};

} // namespace lumalink::effects
