#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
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

lumalink::render::EffectParameterValue makeFloatValue(const float value)
{
    return lumalink::render::EffectParameterValue{value};
}

lumalink::render::EffectParameterValue makeEnumValue(const char* value)
{
    return lumalink::render::EffectParameterValue{std::string(value)};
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
    lumalink::fire::FireHeatFieldPalette palette;
    const lumalink::fire::FireHeatFieldPalette::SettingsEntry settings[] = {
        {lumalink::fire::PaletteResolutionParameterId.data(), "8"},
        {lumalink::fire::CoolingBiasParameterId.data(), "0"},
        {lumalink::fire::FlareIntensityParameterId.data(), "255"},
        {lumalink::fire::HotspotThresholdParameterId.data(), "1"},
    };
    palette.updateSettings(settings);

    const auto stops = palette.stops();
    TEST_ASSERT_EQUAL_UINT32(8, static_cast<uint32_t>(stops.size()));
    TEST_ASSERT_TRUE(stops.back().color['C'] != 0U);
    TEST_ASSERT_TRUE(lumalink::fire::hasEncodedHotspot(stops.back().color));
    TEST_ASSERT_EQUAL_UINT16(65535U, lumalink::fire::readEncodedHotspotLevel(stops.back().color));

    bool foundEncodedHotspot = false;
    bool foundNonZeroHotspot = false;
    for (const auto& stop : stops)
    {
        if (lumalink::fire::hasEncodedHotspot(stop.color))
        {
            foundEncodedHotspot = true;
            foundNonZeroHotspot = foundNonZeroHotspot || (lumalink::fire::readEncodedHotspotLevel(stop.color) > 0U);
        }
    }

    TEST_ASSERT_TRUE(foundEncodedHotspot);
    TEST_ASSERT_TRUE(foundNonZeroHotspot);
}

void test_fire_heat_field_palette_update_produces_time_variant_samples()
{
    lumalink::fire::FireHeatFieldPalette palette;
    const lumalink::fire::FireHeatFieldPalette::SettingsEntry settings[] = {
        {lumalink::fire::PaletteResolutionParameterId.data(), "8"},
        {lumalink::fire::CoolingBiasParameterId.data(), "0"},
        {lumalink::fire::FlareIntensityParameterId.data(), "255"},
        {lumalink::fire::PhaseRateParameterId.data(), "255"},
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
    lumalink::render::FireBrightnessOverlay effect{};
    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface surface(1);
    surface.view()[0] = lumalink::fire::writeEncodedHotspot(lw::Color{10000, 5000, 1000, 0, 0}, 65535U);

    (void)effect.render(surface.view(), palette, lumalink::render::EffectRenderingContext{.renderSequence = 0});

    TEST_ASSERT_EQUAL_UINT16(10000U, surface.pixels()[0]['R']);
    TEST_ASSERT_EQUAL_UINT16(5000U, surface.pixels()[0]['G']);
    TEST_ASSERT_EQUAL_UINT16(1000U, surface.pixels()[0]['B']);
    TEST_ASSERT_EQUAL_UINT16(0U, surface.pixels()[0]['C']);
}

void test_fire_brightness_overlay_can_fall_back_to_derived_hotspot_when_metadata_is_missing()
{
    lumalink::render::FireBrightnessOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::MaximumLevelParameterId, makeFloatValue(1.0f)},
        {lumalink::fire::HotspotSourceParameterId, makeEnumValue(lumalink::fire::HotspotSourceAuto.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface surface(2);
    fillSurface(surface, lw::Color{0, 0, 0, 0, 0});
    surface.view()[0] = lw::Color{40000, 18000, 1000, 0, 0};
    surface.view()[1] = lw::Color{1000, 1000, 40000, 0, 0};

    (void)effect.render(surface.view(), palette, lumalink::render::EffectRenderingContext{.renderSequence = 0});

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
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}