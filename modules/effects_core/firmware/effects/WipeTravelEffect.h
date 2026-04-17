#pragma once

#include <LumaLinkJson.h>

#include <algorithm>
#include <cstdint>
#include <tuple>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundColorSampler.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/SampleOptionsSpec.h"
#include "modules/effects_core/firmware/effects/TravelBlendState.h"
#include "modules/effects_core/firmware/effects/TravelMode.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"

namespace lumalink::effects
{

struct WipeTravelEffectSettingsPublic
{
    float travelDurationSeconds = 2.0f;
    float edgeSoftness = 0.0f;
    BackgroundMode backgroundMode = BackgroundMode::Black;
    TravelMode travelMode = TravelMode::OneWayReset;
    lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions = makeDefaultSampleOptions();
    bool scalePalette = false;
    uint32_t paletteStep = DefaultPaletteStep;
};

struct WipeTravelEffectSettingsNormalized
{
    rendering_rate_t travelRate = rateFromCycleDurationSeconds(2.0f);
    uint16_t edgeSoftness = 0U;
    BackgroundMode backgroundMode = BackgroundMode::Black;
    TravelMode travelMode = TravelMode::OneWayReset;
    lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions = makeDefaultSampleOptions();
    bool scalePalette = false;
    uint32_t paletteStep = DefaultPaletteStep;
};

using WipeTravelEffectSettingsPublicSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"travelDurationSeconds", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"edgeSoftness", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"backgroundMode", BackgroundModeSpec>,
                                 lumalink::json::spec::field<"travelMode", TravelModeSpec>,
                                 lumalink::json::spec::field<"samplingOptions", lumalink::effects::SampleOptionsSpec>,
                                 lumalink::json::spec::field<"scalePalette", lumalink::json::spec::boolean<>>,
                                 lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using WipeTravelEffectSettingsNormalizationSpec = lumalink::effects::normalization::spec<
    lumalink::effects::normalization::rate_from_cycle_duration_seconds,
    lumalink::effects::normalization::unit_interval<float>,
    lumalink::effects::normalization::passthrough<BackgroundMode>,
    lumalink::effects::normalization::passthrough<TravelMode>,
    lumalink::effects::normalization::passthrough<lw::colors::palettes::PaletteSampleOptions<lw::Color>>,
    lumalink::effects::normalization::passthrough<bool>,
    lumalink::effects::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

using WipeTravelEffectBase = TypedEffect<WipeTravelEffectSettingsPublic, WipeTravelEffectSettingsPublicSpec,
                                         WipeTravelEffectSettingsNormalized, WipeTravelEffectSettingsNormalizationSpec>;

class WipeTravelEffect : public WipeTravelEffectBase
{
  public:
    using WipeTravelEffectBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x5452464Cu;
    static constexpr float DefaultTravelDurationSeconds = 2.0f;

    WipeTravelEffect() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    uint32_t computeScheduleHint(const render::EffectRenderingContext&) const override
    {
        return computeRateBasedScheduleHint(settings_.travelRate);
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const render::EffectRenderingContext& timingContext) override
    {
        palette.update(settings_.paletteStep);

        if (pixels.size() == 0U)
        {
            return;
        }

        const auto options = samplingOptionsForRender(settings_, pixels.size());
        auto sampler = WipeTravelSampler(palette, pixels.size(), timingContext, settings_, options);
        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
    }

  private:
    class WipeTravelSampler
    {
      public:
        WipeTravelSampler(RuntimePaletteInterface& palette, size_t pixelCount,
                          const render::EffectRenderingContext& timingContext,
                          const WipeTravelEffectSettingsNormalized& settings,
                          const lw::colors::palettes::PaletteSampleOptions<lw::Color>& options)
            : foreground_(palette, options, 0), background_(palette, settings.backgroundMode, options, 0),
              pixelCount_(pixelCount),
              seamPosition_(computeTickTravelBlendState(timingContext, settings.travelRate,
                                                        settings.travelMode == TravelMode::BounceRefill)
                                .seamPosition),
              halfSoftness_(static_cast<uint16_t>(settings.edgeSoftness >> 1U))
        {
        }

        lw::Color operator()(size_t paletteIndex) const
        {
            const lw::Color foreground = foreground_(paletteIndex);
            const lw::Color background = background_(paletteIndex);
            return blendColor(foreground, background, computeBlendAmount(computePixelPosition(paletteIndex)));
        }

      private:
        uint16_t computePixelPosition(size_t paletteIndex) const
        {
            if (pixelCount_ <= 1U)
            {
                return 0U;
            }

            return scaleClosedRatioToU16(static_cast<uint32_t>(paletteIndex), static_cast<uint32_t>(pixelCount_ - 1U));
        }

        uint16_t computeBlendAmount(uint16_t pixelPosition) const
        {
            if (seamPosition_ >= 65535U)
            {
                return 0U;
            }

            if (halfSoftness_ == 0U)
            {
                return pixelPosition >= seamPosition_ ? 65535U : 0U;
            }

            const uint16_t lowerBound =
                seamPosition_ > halfSoftness_ ? static_cast<uint16_t>(seamPosition_ - halfSoftness_) : 0U;
            const uint16_t upperBound = static_cast<uint16_t>(std::min<uint32_t>(
                65535U, static_cast<uint32_t>(seamPosition_) + static_cast<uint32_t>(halfSoftness_)));

            if (pixelPosition <= lowerBound)
            {
                return 0U;
            }

            if (pixelPosition >= upperBound)
            {
                return 65535U;
            }

            if (upperBound <= lowerBound)
            {
                return pixelPosition >= seamPosition_ ? 65535U : 0U;
            }

            const uint16_t normalized = scaleRatioToU16(static_cast<uint32_t>(pixelPosition - lowerBound),
                                                        static_cast<uint32_t>(upperBound - lowerBound));
            return smoothstepUnitU16(normalized);
        }

        static lw::Color blendColor(const lw::Color& foreground, const lw::Color& background, uint16_t progress)
        {
            return lw::Color{
                interpolateUnitU16(foreground['R'], background['R'], progress),
                interpolateUnitU16(foreground['G'], background['G'], progress),
                interpolateUnitU16(foreground['B'], background['B'], progress),
                interpolateUnitU16(foreground['C'], background['C'], progress),
                interpolateUnitU16(foreground['W'], background['W'], progress),
            };
        }

        const lw::colors::palettes::SinglePaletteSampler<lw::Color> foreground_;
        const BackgroundColorSampler background_;
        size_t pixelCount_ = 0U;
        uint16_t seamPosition_ = 65535U;
        uint16_t halfSoftness_ = 0U;
    };
};

} // namespace lumalink::effects
