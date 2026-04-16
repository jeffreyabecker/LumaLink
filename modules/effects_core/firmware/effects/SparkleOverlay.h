#pragma once

#include <LumaLinkJson.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "render/BaseEffect.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"

namespace lumalink::render
{

struct SparkleOverlaySettingsPublic
{
    float churnDurationSeconds;
    float density;
    effects_helper::BackgroundMode backgroundMode;
    float backgroundLevel;
    uint32_t paletteStep;
};

struct SparkleOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t churnRate;
    uint16_t density;
    effects_helper::BackgroundMode backgroundMode;
    uint16_t backgroundLevel;
    uint32_t paletteStep;
};

using SparkleOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"churnDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"density", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"backgroundLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using SparkleOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

class SparkleOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x53504B4Fu;
    static constexpr float DefaultChurnDurationSeconds = 0.15f;
    static constexpr uint16_t DefaultDensity = 7864U;
    static constexpr uint16_t DefaultBackgroundLevel = 0U;

    SparkleOverlay() = default;

     uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        settings_ = parameterSettingsApplicator_.apply(parameters, context, settings_);
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        if (pixels.size() == 0U)
        {
            return;
        }

        palette.update(settings_.paletteStep);

        const auto options = makeSamplingOptions();
        const effects_helper::BackgroundColorSampler backgroundSampler(palette, settings_.backgroundMode, options);
        const uint16_t densityThreshold = settings_.density;
        const uint16_t backgroundLevel = settings_.backgroundLevel;

        if (settings_.churnRate == 0)
        {
            for (size_t index = 0; index < pixels.size(); ++index)
            {
                pixels[index] = scaleColor(backgroundSampler(index), backgroundLevel);
            }

            return;
        }

        const uint32_t sparkleBucket =
            static_cast<uint32_t>(effects_helper::computeRateIncrement(timingContext.tickIndex, settings_.churnRate));

        for (size_t index = 0; index < pixels.size(); ++index)
        {
            if (isSparkActive(index, sparkleBucket, densityThreshold))
            {
                continue;
            }

            pixels[index] = scaleColor(backgroundSampler(index), backgroundLevel);
        }
    }

  private:
    struct SparkleSettings
    {
        effects_helper::rendering_rate_t churnRate = effects_helper::rateFromCycleDurationSeconds(DefaultChurnDurationSeconds);
        uint16_t density = DefaultDensity;
        effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
        uint16_t backgroundLevel = DefaultBackgroundLevel;
        uint32_t paletteStep = effects_helper::DefaultPaletteStep;
    };

    class SparkleSettingsApplicator : public effects_helper::DynamicSettingsApplicator<SparkleSettings>
    {
      public:
        SparkleSettingsApplicator()
            : effects_helper::DynamicSettingsApplicator<SparkleSettings>(makeApplicators())
        {
        }

      private:
         static effects_helper::ParameterApplicatorMap<SparkleSettings> makeApplicators()
        {
            return effects_helper::ParameterApplicatorBuilder<SparkleSettings>()
                .addCycleDurationValue(effects_helper::ChurnRateParameterId,
                                       [](SparkleSettings& settings, const effects_helper::rendering_rate_t value)
                                       { settings.churnRate = value; })
                .addUnitIntervalValue(effects_helper::DensityParameterId,
                                      [](SparkleSettings& settings, const uint16_t value)
                                      { settings.density = value; })
                .addUnitIntervalValue(effects_helper::BackgroundLevelParameterId,
                                      [](SparkleSettings& settings, const uint16_t value)
                                      { settings.backgroundLevel = value; })
                .addEnumValue(effects_helper::BackgroundModeParameterId,
                              std::span<const std::pair<std::string_view, effects_helper::BackgroundMode>>(
                                  effects_helper::BackgroundModeMapping),
                              effects_helper::BackgroundMode::Fill,
                              [](SparkleSettings& settings, const effects_helper::BackgroundMode value)
                              { settings.backgroundMode = value; })
                .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                          [](SparkleSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

     static lw::colors::palettes::PaletteSampleOptions<lw::Color> makeSamplingOptions()
    {
        return effects_helper::makeDefaultSampleOptions();
    }

     static uint32_t hash32(uint32_t value)
    {
        value += 0x9E3779B9u;
        value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
        value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
        return value ^ (value >> 16U);
    }

     static bool isSparkActive(const size_t pixelIndex, const uint32_t sparkleBucket,
                                            const uint16_t densityThreshold)
    {
        if (densityThreshold == 0U)
        {
            return false;
        }

        if (densityThreshold == 65535U)
        {
            return true;
        }

        const uint32_t mixed = hash32(static_cast<uint32_t>(pixelIndex) * 0x27D4EB2Du ^ sparkleBucket ^ SyncTypeCode);
        return static_cast<uint16_t>(mixed >> 16U) < densityThreshold;
    }

     static lw::Color scaleColor(const lw::Color& color, const uint16_t level)
    {
        return lw::Color{
            effects_helper::scaleUnitU16(color['R'], level), effects_helper::scaleUnitU16(color['G'], level),
            effects_helper::scaleUnitU16(color['B'], level), effects_helper::scaleUnitU16(color['C'], level),
            effects_helper::scaleUnitU16(color['W'], level),
        };
    }

    SparkleSettingsApplicator parameterSettingsApplicator_{};
    SparkleSettings settings_{};
};

} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::SparkleOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::SparkleOverlaySettingsPublic::churnDurationSeconds,
        &lumalink::render::SparkleOverlaySettingsPublic::density,
        &lumalink::render::SparkleOverlaySettingsPublic::backgroundMode,
        &lumalink::render::SparkleOverlaySettingsPublic::backgroundLevel,
        &lumalink::render::SparkleOverlaySettingsPublic::paletteStep);
};