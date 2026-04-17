#pragma once

#include <LumaLinkJson.h>

#include <cstdint>
#include <tuple>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/SampleOptionsSpec.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"

namespace lumalink::effects
{

struct FillEffectSettingsPublic
{
    float scrollDurationSeconds = 10.0f;
    lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions = makeDefaultSampleOptions();
    bool scalePalette = false;
    uint32_t paletteStep = DefaultPaletteStep;
};

struct FillEffectSettings
{
    rendering_rate_t scrollRate = rateFromCycleDurationSeconds(10.0f);
    lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions = makeDefaultSampleOptions();
    bool scalePalette = false;
    uint32_t paletteStep = DefaultPaletteStep;
};

using FillEffectSettingsPublicSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"scrollDurationSeconds", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"samplingOptions", lumalink::effects::SampleOptionsSpec>,
                                 lumalink::json::spec::field<"scalePalette", lumalink::json::spec::boolean<>>,
                                 lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using FillEffectSettingsNormalizationSpec = lumalink::effects::normalization::spec<
    lumalink::effects::normalization::rate_from_cycle_duration_seconds,
    lumalink::effects::normalization::passthrough<lw::colors::palettes::PaletteSampleOptions<lw::Color>>,
    lumalink::effects::normalization::passthrough<bool>,
    lumalink::effects::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

using FillEffectBase = TypedEffect<FillEffectSettingsPublic, FillEffectSettingsPublicSpec, FillEffectSettings,
                                   FillEffectSettingsNormalizationSpec>;

class FillEffect : public FillEffectBase
{
  public:
    using FillEffectBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x46494C4Cu;
    static constexpr float DefaultScrollDurationSeconds = 10.0f;

    FillEffect() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    uint32_t computeScheduleHint(const render::EffectRenderingContext&) const override
    {
        return computeRateBasedScheduleHint(settings_.scrollRate);
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const render::EffectRenderingContext& timingContext) override
    {
        const uint32_t paletteStep = settings_.scrollRate.isZero() ? 0U : settings_.paletteStep;
        palette.update(paletteStep);

        if (pixels.size() == 0U)
        {
            return;
        }

        const size_t phaseOffset = computeTickPalettePhaseIndex(timingContext, settings_.scrollRate, uint16_t{0U});
        (void)lw::colors::palettes::samplePalette(palette, static_cast<size_t>(phaseOffset), pixels,
                                                  samplingOptionsForRender(settings_, pixels.size()));
    }
};

} // namespace lumalink::effects
