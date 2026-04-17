#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <LumaLinkJson.h>

#include "modules/effects_core/firmware/effects/ColorLoopEffect.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/FillEffect.h"
#include "modules/effects_core/firmware/effects/IntensityInTimeOverlay.h"
#include "modules/effects_core/firmware/effects/SparkleOverlay.h"
#include "modules/effects_core/firmware/effects/WipeTravelEffect.h"

namespace
{

template <typename Target, typename Spec> Target deserializeOrFail(const std::string_view source)
{
    const auto decoded = lumalink::json::deserialize<Target, Spec>(source);
    TEST_ASSERT_TRUE(decoded.has_value());
    return *decoded;
}

} // namespace

void test_effect_settings_public_specs_deserialize_fill_effect_settings()
{
    const auto settings = deserializeOrFail<lumalink::effects::FillEffectSettingsPublic,
                                            lumalink::effects::FillEffectSettingsPublicSpec>(
        R"({"scrollDurationSeconds":3.5,"samplingOptions":{"brightnessScale":12345,"outOfRangeColor":"102030","wrapMode":"mirror","blendMode":"smoothstep","tieBreakPolicy":"left","quantizedLevels":5,"scaledSampleCount":16},"scalePalette":true,"paletteStep":17})");

    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 3.5F, settings.scrollDurationSeconds);
    TEST_ASSERT_EQUAL_UINT16(12345U, settings.samplingOptions.brightnessScale);
    TEST_ASSERT_TRUE(settings.samplingOptions.wrapMode == lw::colors::palettes::WrapMode::Mirror);
    TEST_ASSERT_TRUE(settings.samplingOptions.blendMode == lw::colors::palettes::BlendMode::Smoothstep);
    TEST_ASSERT_TRUE(settings.scalePalette);
    TEST_ASSERT_EQUAL_UINT32(17U, settings.paletteStep);
}

void test_effect_settings_normalization_maps_colorloop_public_values_to_runtime_values()
{
    const lumalink::effects::ColorLoopSettingsPublic publicSettings{
        .scrollDurationSeconds = 2.5f,
        .phaseOffsetFraction = 1.5f,
        .scalePalette = true,
        .paletteStep = static_cast<uint32_t>(lumalink::PaletteDomainMaxIndex) + 7U,
    };
    const lumalink::render::EffectRenderingContext context{
        .millisecondsPerTick = 20U,
    };

    const auto normalized =
        lumalink::effects::normalization::normalize<lumalink::effects::ColorLoopSettingsNormalized,
                                                    lumalink::effects::ColorLoopSettingsNormalizationSpec>(
            publicSettings, context);

    const auto expectedRate =
        lumalink::effects::rateFromCycleDurationSeconds(publicSettings.scrollDurationSeconds, context);

    TEST_ASSERT_EQUAL_INT32(expectedRate.rawValue(), normalized.scrollRate.rawValue());
    TEST_ASSERT_EQUAL_UINT16(65535U, normalized.phaseOffsetFraction);
    TEST_ASSERT_TRUE(normalized.scalePalette);
    TEST_ASSERT_EQUAL_UINT32(lumalink::PaletteDomainMaxIndex, normalized.paletteStep);
}

void test_effect_settings_normalization_clamps_unit_interval_values_below_zero()
{
    const lumalink::effects::ColorLoopSettingsPublic publicSettings{
        .scrollDurationSeconds = 0.0f,
        .phaseOffsetFraction = -0.25f,
        .scalePalette = false,
        .paletteStep = 0U,
    };

    const auto normalized =
        lumalink::effects::normalization::normalize<lumalink::effects::ColorLoopSettingsNormalized,
                                                    lumalink::effects::ColorLoopSettingsNormalizationSpec>(
            publicSettings);

    TEST_ASSERT_TRUE(normalized.scrollRate.isZero());
    TEST_ASSERT_EQUAL_UINT16(0U, normalized.phaseOffsetFraction);
    TEST_ASSERT_FALSE(normalized.scalePalette);
    TEST_ASSERT_EQUAL_UINT32(0U, normalized.paletteStep);
}

void test_effect_settings_public_specs_deserialize_intensity_in_time_overlay_settings()
{
    const auto settings = deserializeOrFail<lumalink::effects::IntensityInTimeOverlaySettingsPublic,
                                            lumalink::effects::IntensityInTimeOverlaySettingsPublicSpec>(
        R"({"cycleDurationSeconds":6.0,"waveform":"triangle","phaseOffsetFraction":0.25,"phaseSkew":0.75,"minimumLevel":0.1,"maximumLevel":0.9,"backgroundMode":"average","paletteStep":3})");

    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 6.0F, settings.cycleDurationSeconds);
    TEST_ASSERT_TRUE(settings.waveform == lumalink::effects::Waveform::Triangle);
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.25F, settings.phaseOffsetFraction);
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.75F, settings.phaseSkew);
    TEST_ASSERT_TRUE(settings.backgroundMode == lumalink::effects::BackgroundMode::Average);
    TEST_ASSERT_EQUAL_UINT32(3U, settings.paletteStep);
}

void test_effect_settings_normalization_maps_intensity_in_time_public_values_to_runtime_values()
{
    const lumalink::effects::IntensityInTimeOverlaySettingsPublic publicSettings{
        .cycleDurationSeconds = 4.0f,
        .waveform = lumalink::effects::Waveform::Saw,
        .phaseOffsetFraction = 0.5f,
        .phaseSkew = 1.5f,
        .minimumLevel = -0.25f,
        .maximumLevel = 0.75f,
        .backgroundMode = lumalink::effects::BackgroundMode::FillComplimentary,
        .paletteStep = static_cast<uint32_t>(lumalink::PaletteDomainMaxIndex) + 9U,
    };
    const lumalink::render::EffectRenderingContext context{
        .millisecondsPerTick = 25U,
    };

    const auto normalized =
        lumalink::effects::normalization::normalize<lumalink::effects::IntensityInTimeOverlaySettingsNormalized,
                                                    lumalink::effects::IntensityInTimeOverlaySettingsNormalizationSpec>(
            publicSettings, context);

    const auto expectedRate =
        lumalink::effects::rateFromCycleDurationSeconds(publicSettings.cycleDurationSeconds, context);

    TEST_ASSERT_EQUAL_INT32(expectedRate.rawValue(), normalized.cycleRate.rawValue());
    TEST_ASSERT_TRUE(normalized.waveform == lumalink::effects::Waveform::Saw);
    TEST_ASSERT_EQUAL_UINT16(32768U, normalized.phaseOffsetFraction);
    TEST_ASSERT_EQUAL_UINT16(65535U, normalized.phaseSkew);
    TEST_ASSERT_EQUAL_UINT16(0U, normalized.minimumLevel);
    TEST_ASSERT_EQUAL_UINT16(49151U, normalized.maximumLevel);
    TEST_ASSERT_TRUE(normalized.backgroundMode == lumalink::effects::BackgroundMode::FillComplimentary);
    TEST_ASSERT_EQUAL_UINT32(lumalink::PaletteDomainMaxIndex, normalized.paletteStep);
}

void test_effect_settings_normalization_maps_wipe_travel_public_values_to_runtime_values()
{
    const lumalink::effects::WipeTravelEffectSettingsPublic publicSettings{
        .travelDurationSeconds = 1.25f,
        .edgeSoftness = 0.6f,
        .backgroundMode = lumalink::effects::BackgroundMode::Brightest,
        .travelMode = lumalink::effects::TravelMode::BounceRefill,
        .samplingOptions =
            {
                .brightnessScale = 22222U,
                .outOfRangeColor = lw::Color{100, 200, 300, 0, 0},
                .wrapMode = lw::colors::palettes::WrapMode::HoldLast,
                .blendMode = lw::colors::palettes::BlendMode::Cosine,
                .tieBreakPolicy = lw::colors::palettes::TieBreakPolicy::Right,
                .quantizedLevels = 11U,
                .scaledSampleCount = 9U,
            },
        .scalePalette = true,
        .paletteStep = 99U,
    };
    const lumalink::render::EffectRenderingContext context{
        .millisecondsPerTick = 20U,
    };

    const auto normalized =
        lumalink::effects::normalization::normalize<lumalink::effects::WipeTravelEffectSettingsNormalized,
                                                    lumalink::effects::WipeTravelEffectSettingsNormalizationSpec>(
            publicSettings, context);

    const auto expectedRate =
        lumalink::effects::rateFromCycleDurationSeconds(publicSettings.travelDurationSeconds, context);

    TEST_ASSERT_EQUAL_INT32(expectedRate.rawValue(), normalized.travelRate.rawValue());
    TEST_ASSERT_EQUAL_UINT16(39321U, normalized.edgeSoftness);
    TEST_ASSERT_TRUE(normalized.backgroundMode == lumalink::effects::BackgroundMode::Brightest);
    TEST_ASSERT_TRUE(normalized.travelMode == lumalink::effects::TravelMode::BounceRefill);
    TEST_ASSERT_EQUAL_UINT16(22222U, normalized.samplingOptions.brightnessScale);
    TEST_ASSERT_TRUE(normalized.samplingOptions.wrapMode == lw::colors::palettes::WrapMode::HoldLast);
    TEST_ASSERT_TRUE(normalized.samplingOptions.blendMode == lw::colors::palettes::BlendMode::Cosine);
    TEST_ASSERT_TRUE(normalized.scalePalette);
    TEST_ASSERT_EQUAL_UINT32(99U, normalized.paletteStep);
}

void test_effect_settings_public_specs_deserialize_sparkle_overlay_settings()
{
    const auto settings = deserializeOrFail<lumalink::effects::SparkleOverlaySettingsPublic,
                                            lumalink::effects::SparkleOverlaySettingsPublicSpec>(
        R"({"churnDurationSeconds":0.2,"density":0.4,"backgroundMode":"darkest","backgroundLevel":0.15,"paletteStep":7})");

    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.2F, settings.churnDurationSeconds);
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.4F, settings.density);
    TEST_ASSERT_TRUE(settings.backgroundMode == lumalink::effects::BackgroundMode::Darkest);
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.15F, settings.backgroundLevel);
    TEST_ASSERT_EQUAL_UINT32(7U, settings.paletteStep);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_effect_settings_public_specs_deserialize_fill_effect_settings);
    RUN_TEST(test_effect_settings_normalization_maps_colorloop_public_values_to_runtime_values);
    RUN_TEST(test_effect_settings_normalization_clamps_unit_interval_values_below_zero);
    RUN_TEST(test_effect_settings_public_specs_deserialize_intensity_in_time_overlay_settings);
    RUN_TEST(test_effect_settings_normalization_maps_intensity_in_time_public_values_to_runtime_values);
    RUN_TEST(test_effect_settings_normalization_maps_wipe_travel_public_values_to_runtime_values);
    RUN_TEST(test_effect_settings_public_specs_deserialize_sparkle_overlay_settings);
    return UNITY_END();
}

int run_test_a5_effect_settings_normalization()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}