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

    lw::PixelView<lw::Color>& view() { return view_; }

    const std::vector<lw::Color>& pixels() const { return pixels_; }

  private:
    [[nodiscard]] lw::PixelView<lw::Color>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<lw::PixelView<lw::Color>::ChunkType> makeChunkSpan()
    {
        return {chunks_.data(), chunks_.size()};
    }

    std::vector<lw::Color> pixels_{};
    std::vector<lw::PixelView<lw::Color>::ChunkType> chunks_{};
    lw::PixelView<lw::Color> view_;
};

LumaLink::Render::EffectParameterValue makeFloatValue(const float value)
{
    return LumaLink::Render::EffectParameterValue{value};
}

LumaLink::Render::EffectParameterValue makeEnumValue(const char* value)
{
    return LumaLink::Render::EffectParameterValue{std::string(value)};
}

void fillSurface(PixelSurface& surface, const lw::Color& color)
{
    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        surface.view()[index] = color;
    }
}

} // namespace

void test_fire_heat_field_palette_exposes_encoded_hotspot_in_runtime_stops()
{
    LumaLink::Fire::FireHeatFieldPalette palette;
    const LumaLink::Fire::FireHeatFieldPalette::SettingsEntry settings[] = {
        {LumaLink::Fire::PaletteResolutionParameterId.data(), "8"},
        {LumaLink::Fire::CoolingBiasParameterId.data(), "0"},
        {LumaLink::Fire::FlareIntensityParameterId.data(), "255"},
        {LumaLink::Fire::HotspotThresholdParameterId.data(), "1"},
    };
    palette.updateSettings(settings);

    const auto stops = palette.stops();
    TEST_ASSERT_EQUAL_UINT32(8, static_cast<uint32_t>(stops.size()));
    TEST_ASSERT_TRUE(stops.back().color['C'] != 0U);
    TEST_ASSERT_TRUE(LumaLink::Fire::hasEncodedHotspot(stops.back().color));
    TEST_ASSERT_EQUAL_UINT16(65535U, LumaLink::Fire::readEncodedHotspotLevel(stops.back().color));

    bool foundEncodedHotspot = false;
    bool foundNonZeroHotspot = false;
    for (const auto& stop : stops)
    {
        if (LumaLink::Fire::hasEncodedHotspot(stop.color))
        {
            foundEncodedHotspot = true;
            foundNonZeroHotspot = foundNonZeroHotspot || (LumaLink::Fire::readEncodedHotspotLevel(stop.color) > 0U);
        }
    }

    TEST_ASSERT_TRUE(foundEncodedHotspot);
    TEST_ASSERT_TRUE(foundNonZeroHotspot);
}

void test_fire_heat_field_palette_update_produces_time_variant_samples()
{
    LumaLink::Fire::FireHeatFieldPalette palette;
    const LumaLink::Fire::FireHeatFieldPalette::SettingsEntry settings[] = {
        {LumaLink::Fire::PaletteResolutionParameterId.data(), "8"},
        {LumaLink::Fire::CoolingBiasParameterId.data(), "0"},
        {LumaLink::Fire::FlareIntensityParameterId.data(), "255"},
        {LumaLink::Fire::PhaseRateParameterId.data(), "255"},
    };
    palette.updateSettings(settings);

    std::vector<lw::Color> before(8);
    std::vector<lw::Color> after(8);

    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(palette, 0, before));
    palette.update(1);
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(palette, 0, after));

    TEST_ASSERT_FALSE(before == after);
}

void test_fire_brightness_overlay_uses_encoded_hotspot_and_clears_metadata()
{
    LumaLink::Render::FireBrightnessOverlay effect{};
    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{});
    PixelSurface surface(1);
    surface.view()[0] = LumaLink::Fire::writeEncodedHotspot(lw::Color{10000, 5000, 1000, 0, 0}, 65535U);

    (void)effect.render(surface.view(), palette, LumaLink::Render::EffectRenderingContext{.renderSequence = 0});

    TEST_ASSERT_EQUAL_UINT16(10000U, surface.pixels()[0]['R']);
    TEST_ASSERT_EQUAL_UINT16(5000U, surface.pixels()[0]['G']);
    TEST_ASSERT_EQUAL_UINT16(1000U, surface.pixels()[0]['B']);
    TEST_ASSERT_EQUAL_UINT16(0U, surface.pixels()[0]['C']);
}

void test_fire_brightness_overlay_can_fall_back_to_derived_hotspot_when_metadata_is_missing()
{
    LumaLink::Render::FireBrightnessOverlay effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {LumaLink::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
        {LumaLink::Fire::HotspotSourceParameterId, makeEnumValue(LumaLink::Fire::HotspotSourceAuto.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{});
    PixelSurface surface(2);
    fillSurface(surface, lw::Color{0, 0, 0, 0, 0});
    surface.view()[0] = lw::Color{40000, 18000, 1000, 0, 0};
    surface.view()[1] = lw::Color{1000, 1000, 40000, 0, 0};

    (void)effect.render(surface.view(), palette, LumaLink::Render::EffectRenderingContext{.renderSequence = 0});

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
    return LumaLink::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}