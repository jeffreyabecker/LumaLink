#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/FlickerOverlay.h"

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

PicoLED::Render::EffectParameterValue makeIntValue(const int32_t value)
{
    return PicoLED::Render::EffectParameterValue{value};
}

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

uint32_t hash32(uint32_t value)
{
    value += 0x9E3779B9u;
    value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
    value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
    return value ^ (value >> 16U);
}

std::size_t computeEnvelopeCount(const std::size_t pixelCount, const float density)
{
    if (pixelCount == 0U)
    {
        return 0U;
    }

    const uint16_t densityThreshold = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(density);
    if (densityThreshold == 0U)
    {
        return 0U;
    }

    const uint32_t scaled = static_cast<uint32_t>(pixelCount) * static_cast<uint32_t>(densityThreshold) + 32767U;
    const std::size_t count = static_cast<std::size_t>(scaled / 65535U);
    return std::clamp<std::size_t>(count == 0U ? 1U : count, 1U, pixelCount);
}

uint16_t computeEnvelopeTargetLevel(const std::size_t envelopeIndex, const uint32_t segmentIndex,
                                    const uint16_t maxBlend)
{
    const uint32_t seed = hash32(static_cast<uint32_t>(envelopeIndex) * 0x27D4EB2Du ^ (segmentIndex * 0x165667B1u) ^
                                 PicoLED::Render::FlickerOverlay::SyncTypeCode);
    const uint16_t first = static_cast<uint16_t>(seed >> 16U);
    const uint16_t second = static_cast<uint16_t>(hash32(seed ^ 0xA5A5A5A5u) >> 16U);
    const uint16_t biased = PicoLED::Render::EffectsHelper::scaleUnitU16(first, second);
    return PicoLED::Render::EffectsHelper::scaleUnitU16(maxBlend, biased);
}

uint16_t computeEnvelopeBlendLevel(const std::size_t envelopeIndex, const uint32_t frameNumber,
                                   const uint32_t cycleTimeMs, const uint16_t maxBlend)
{
    if (cycleTimeMs == 0U)
    {
        return computeEnvelopeTargetLevel(envelopeIndex, 0U, maxBlend);
    }

    const uint32_t timeOffset =
        hash32(static_cast<uint32_t>(envelopeIndex) ^ PicoLED::Render::FlickerOverlay::SyncTypeCode) % cycleTimeMs;
    const uint32_t adjustedFrameNumber = frameNumber + timeOffset;
    const uint32_t segmentIndex = adjustedFrameNumber / cycleTimeMs;
    const uint32_t elapsedWithinSegment = adjustedFrameNumber % cycleTimeMs;
    const uint16_t segmentProgress = PicoLED::Render::EffectsHelper::scaleRatioToU16(elapsedWithinSegment, cycleTimeMs);

    const uint16_t startLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex, maxBlend);
    const uint16_t endLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex + 1U, maxBlend);
    return PicoLED::Render::EffectsHelper::interpolateUnitU16(startLevel, endLevel, segmentProgress);
}

uint16_t computePixelBlendLevel(const std::size_t pixelIndex, const std::size_t pixelCount, const uint32_t frameNumber,
                                const std::size_t envelopeCount, const uint32_t cycleTimeMs, const uint16_t maxBlend)
{
    if (envelopeCount == 1U || pixelCount <= 1U)
    {
        return computeEnvelopeBlendLevel(0U, frameNumber, cycleTimeMs, maxBlend);
    }

    const uint32_t numerator = static_cast<uint32_t>(pixelIndex) * static_cast<uint32_t>(envelopeCount - 1U);
    const uint32_t denominator = static_cast<uint32_t>(pixelCount - 1U);
    const std::size_t leftIndex =
        std::min<std::size_t>(static_cast<std::size_t>(numerator / denominator), envelopeCount - 1U);

    if (leftIndex >= envelopeCount - 1U)
    {
        return computeEnvelopeBlendLevel(envelopeCount - 1U, frameNumber, cycleTimeMs, maxBlend);
    }

    const uint32_t remainder = numerator % denominator;
    const uint16_t fraction = PicoLED::Render::EffectsHelper::scaleRatioToU16(remainder, denominator);
    const uint16_t leftLevel = computeEnvelopeBlendLevel(leftIndex, frameNumber, cycleTimeMs, maxBlend);
    const uint16_t rightLevel = computeEnvelopeBlendLevel(leftIndex + 1U, frameNumber, cycleTimeMs, maxBlend);
    return PicoLED::Render::EffectsHelper::interpolateUnitU16(leftLevel, rightLevel, fraction);
}

PicoLED::Color blendColor(const PicoLED::Color& foreground, const PicoLED::Color& background, const uint16_t progress)
{
    return PicoLED::Color{
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['R'], background['R'], progress),
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['G'], background['G'], progress),
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['B'], background['B'], progress),
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['C'], background['C'], progress),
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['W'], background['W'], progress),
    };
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_flicker_overlay_with_zero_density_preserves_foreground()
{
    PicoLED::Render::FlickerOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::FlickerDepthParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::DensityParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeWhite.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::color1(PicoLED::Color{});
    PixelSurface surface(3);
    fillSurface(surface, PicoLED::Color{6000, 1000, 500, 0, 0});

    (void)effect.render(surface.view(), palette, 0);

    const PicoLED::Color expected{6000, 1000, 500, 0, 0};

    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_flicker_overlay_uses_static_multi_envelope_field_when_cycle_time_is_zero()
{
    PicoLED::Render::FlickerOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::FlickerDepthParameterId, makeFloatValue(0.75f)},
        {PicoLED::Render::EffectsHelper::DensityParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::color1(PicoLED::Color{});
    PixelSurface surface(4);
    fillSurface(surface, PicoLED::Color{8000, 2000, 1000, 0, 0});

    (void)effect.render(surface.view(), palette, 0);

    const std::size_t envelopeCount = computeEnvelopeCount(surface.pixels().size(), 0.5f);
    const uint16_t maxBlend = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f);

    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        const uint16_t blendLevel =
            computePixelBlendLevel(index, surface.pixels().size(), 0U, envelopeCount, 0U, maxBlend);
        const PicoLED::Color expected =
            blendColor(PicoLED::Color{8000, 2000, 1000, 0, 0}, PicoLED::Color{}, blendLevel);
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}

void test_flicker_overlay_blends_foreground_toward_fill_background_without_changing_palette_logic()
{
    PicoLED::Render::FlickerOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::FlickerDepthParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::DensityParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeFill.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|255,00FF00");
    PixelSurface surface(2);
    fillSurface(surface, PicoLED::Color{6000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, 250);

    const std::size_t envelopeCount = computeEnvelopeCount(surface.pixels().size(), 1.0f);
    const uint16_t maxBlend = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f);

    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        const uint16_t blendLevel =
            computePixelBlendLevel(index, surface.pixels().size(), 250U, envelopeCount, 1000U, maxBlend);
        const PicoLED::Color background =
            lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), index, {});
        const PicoLED::Color expected = blendColor(PicoLED::Color{6000, 0, 0, 0, 0}, background, blendLevel);
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_flicker_overlay_with_zero_density_preserves_foreground);
    RUN_TEST(test_flicker_overlay_uses_static_multi_envelope_field_when_cycle_time_is_zero);
    RUN_TEST(test_flicker_overlay_blends_foreground_toward_fill_background_without_changing_palette_logic);
    return UNITY_END();
}