#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/fire/firmware/FireBrightnessOverlay.h"
#include "modules/fire/firmware/FireHeatFieldPalette.h"
#include "modules/fire/firmware/FireHotspotCodec.h"
#include "TestPaletteFactories.h"

namespace
{

class PixelSurface
{
  public:
    explicit PixelSurface(const size_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    PicoLED::PixelView& view() { return view_; }

    const std::vector<PicoLED::Color>& pixels() const { return pixels_; }

  private:
    [[nodiscard]] PicoLED::PixelView::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<PicoLED::PixelView::ChunkType> makeChunkSpan() { return {chunks_.data(), chunks_.size()}; }

    std::vector<PicoLED::Color> pixels_{};
    std::vector<PicoLED::PixelView::ChunkType> chunks_{};
    PicoLED::PixelView view_;
};

PicoLED::Render::EffectParameterValue makeFloatValue(const float value)
{
    return PicoLED::Render::EffectParameterValue{value};
}

PicoLED::Render::EffectParameterValue makeEnumValue(const char* value)
{
    return PicoLED::Render::EffectParameterValue{std::string(value)};
}

void fillSurface(PixelSurface& surface, const PicoLED::Color& color)
{
    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        surface.view()[index] = color;
    }
}

} // namespace

void test_fire_heat_field_palette_exposes_encoded_hotspot_in_runtime_stops()
{
    PicoLED::Fire::FireHeatFieldPalette palette;
    const PicoLED::Fire::FireHeatFieldPalette::SettingsEntry settings[] = {
        {PicoLED::Fire::PaletteResolutionParameterId.data(), "8"},
        {PicoLED::Fire::CoolingBiasParameterId.data(), "0"},
        {PicoLED::Fire::FlareIntensityParameterId.data(), "255"},
        {PicoLED::Fire::HotspotThresholdParameterId.data(), "1"},
    };
    palette.updateSettings(settings);

    const auto stops = palette.stops();
    TEST_ASSERT_EQUAL_UINT32(8, static_cast<uint32_t>(stops.size()));
    TEST_ASSERT_TRUE(stops.back().color['C'] != 0U);
    TEST_ASSERT_TRUE(PicoLED::Fire::hasEncodedHotspot(stops.back().color));
    TEST_ASSERT_EQUAL_UINT16(65535U, PicoLED::Fire::readEncodedHotspotLevel(stops.back().color));

    bool foundEncodedHotspot = false;
    bool foundNonZeroHotspot = false;
    for (const auto& stop : stops)
    {
        if (PicoLED::Fire::hasEncodedHotspot(stop.color))
        {
            foundEncodedHotspot = true;
            foundNonZeroHotspot = foundNonZeroHotspot || (PicoLED::Fire::readEncodedHotspotLevel(stop.color) > 0U);
        }
    }

    TEST_ASSERT_TRUE(foundEncodedHotspot);
    TEST_ASSERT_TRUE(foundNonZeroHotspot);
}

void test_fire_heat_field_palette_update_produces_time_variant_samples()
{
    PicoLED::Fire::FireHeatFieldPalette palette;
    const PicoLED::Fire::FireHeatFieldPalette::SettingsEntry settings[] = {
        {PicoLED::Fire::PaletteResolutionParameterId.data(), "8"},
        {PicoLED::Fire::CoolingBiasParameterId.data(), "0"},
        {PicoLED::Fire::FlareIntensityParameterId.data(), "255"},
        {PicoLED::Fire::PhaseRateParameterId.data(), "255"},
    };
    palette.updateSettings(settings);

    std::vector<PicoLED::Color> before(8);
    std::vector<PicoLED::Color> after(8);

    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(palette, 0, before));
    palette.update(1);
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(palette, 0, after));

    TEST_ASSERT_FALSE(before == after);
}

void test_fire_brightness_overlay_uses_encoded_hotspot_and_clears_metadata()
{
    PicoLED::Render::FireBrightnessOverlay effect{};
    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(1);
    surface.view()[0] = PicoLED::Fire::writeEncodedHotspot(PicoLED::Color{10000, 5000, 1000, 0, 0}, 65535U);

    (void)effect.render(surface.view(), palette, PicoLED::Render::EffectRenderingContext{.renderSequence = 0});

    TEST_ASSERT_EQUAL_UINT16(10000U, surface.pixels()[0]['R']);
    TEST_ASSERT_EQUAL_UINT16(5000U, surface.pixels()[0]['G']);
    TEST_ASSERT_EQUAL_UINT16(1000U, surface.pixels()[0]['B']);
    TEST_ASSERT_EQUAL_UINT16(0U, surface.pixels()[0]['C']);
}

void test_fire_brightness_overlay_can_fall_back_to_derived_hotspot_when_metadata_is_missing()
{
    PicoLED::Render::FireBrightnessOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
        {PicoLED::Fire::HotspotSourceParameterId, makeEnumValue(PicoLED::Fire::HotspotSourceAuto.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(2);
    fillSurface(surface, PicoLED::Color{0, 0, 0, 0, 0});
    surface.view()[0] = PicoLED::Color{40000, 18000, 1000, 0, 0};
    surface.view()[1] = PicoLED::Color{1000, 1000, 40000, 0, 0};

    (void)effect.render(surface.view(), palette, PicoLED::Render::EffectRenderingContext{.renderSequence = 0});

    TEST_ASSERT_TRUE(surface.pixels()[0]['R'] > surface.pixels()[1]['R']);
    TEST_ASSERT_TRUE(surface.pixels()[0]['G'] > surface.pixels()[1]['G']);
    TEST_ASSERT_EQUAL_UINT16(0U, surface.pixels()[0]['C']);
    TEST_ASSERT_EQUAL_UINT16(0U, surface.pixels()[1]['C']);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_fire_heat_field_palette_exposes_encoded_hotspot_in_runtime_stops);
    RUN_TEST(test_fire_heat_field_palette_update_produces_time_variant_samples);
    RUN_TEST(test_fire_brightness_overlay_uses_encoded_hotspot_and_clears_metadata);
    RUN_TEST(test_fire_brightness_overlay_can_fall_back_to_derived_hotspot_when_metadata_is_missing);
    return UNITY_END();
}

int run_test_a4_fire_chroma_palette()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}