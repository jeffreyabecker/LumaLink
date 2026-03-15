#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class FlickerOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x464C4B4Fu;
    static constexpr uint32_t DefaultCycleTimeMs = 900;
    static constexpr uint16_t DefaultFlickerDepth = 22937U;
    static constexpr uint16_t DefaultDensity = 16384U;

    explicit FlickerOverlay(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, const uint32_t frameNumber) override
    {
        if (pixels.size() == 0U)
        {
            return defaultFrameDelayMs();
        }

        EffectsHelper::updatePalette(palette, settings_);

        const uint16_t maxBlend = settings_.flickerDepth;
        const std::size_t envelopeCount = computeEnvelopeCount(pixels.size(), settings_.density);
        if (maxBlend == 0U || envelopeCount == 0U)
        {
            return defaultFrameDelayMs();
        }

        const auto options = makeSamplingOptions();
        const EffectsHelper::BackgroundColorSampler backgroundSampler(palette, settings_.backgroundMode, options);

        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            const uint16_t blendLevel = computePixelBlendLevel(index, pixels.size(), frameNumber, envelopeCount,
                                                               settings_.cycleTimeMs, maxBlend);
            if (blendLevel == 0U)
            {
                continue;
            }

            pixels[index] = blendColor(pixels[index], backgroundSampler(index), blendLevel);
        }

        return defaultFrameDelayMs();
    }

  private:
    struct ParameterSettings
    {
        uint32_t cycleTimeMs = DefaultCycleTimeMs;
        // Closed unit interval in 0..65535 for maximum blend toward background.
        uint16_t flickerDepth = DefaultFlickerDepth;
        // Closed unit interval in 0..65535 for envelope density across pixels.
        uint16_t density = DefaultDensity;
        EffectsHelper::BackgroundMode backgroundMode = EffectsHelper::BackgroundMode::Black;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeSamplingOptions()
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options;
        options.wrapMode = lw::colors::palettes::WrapMode::Circular;
        options.blendMode = lw::colors::palettes::BlendMode::Linear;
        return options;
    }

    [[nodiscard]] static std::size_t computeEnvelopeCount(const std::size_t pixelCount, const uint16_t density)
    {
        if (pixelCount == 0U)
        {
            return 0U;
        }

        if (density == 0U)
        {
            return 0U;
        }

        const uint32_t scaled = static_cast<uint32_t>(pixelCount) * static_cast<uint32_t>(density) + 32767U;
        const std::size_t count = static_cast<std::size_t>(scaled / 65535U);
        return std::clamp<std::size_t>(count == 0U ? 1U : count, 1U, pixelCount);
    }

    [[nodiscard]] static uint32_t hash32(uint32_t value)
    {
        value += 0x9E3779B9u;
        value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
        value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
        return value ^ (value >> 16U);
    }

    [[nodiscard]] static uint16_t computeEnvelopeTargetLevel(const std::size_t envelopeIndex,
                                                             const uint32_t segmentIndex, const uint16_t maxBlend)
    {
        const uint32_t seed =
            hash32(static_cast<uint32_t>(envelopeIndex) * 0x27D4EB2Du ^ (segmentIndex * 0x165667B1u) ^ SyncTypeCode);
        const uint16_t first = static_cast<uint16_t>(seed >> 16U);
        const uint16_t second = static_cast<uint16_t>(hash32(seed ^ 0xA5A5A5A5u) >> 16U);
        const uint16_t biased = EffectsHelper::scaleUnitU16(first, second);
        return EffectsHelper::scaleUnitU16(maxBlend, biased);
    }

    [[nodiscard]] static uint16_t computeEnvelopeBlendLevel(const std::size_t envelopeIndex, const uint32_t frameNumber,
                                                            const uint32_t cycleTimeMs, const uint16_t maxBlend)
    {
        if (cycleTimeMs == 0U)
        {
            return computeEnvelopeTargetLevel(envelopeIndex, 0U, maxBlend);
        }

        const uint32_t timeOffset = hash32(static_cast<uint32_t>(envelopeIndex) ^ SyncTypeCode) % cycleTimeMs;
        const uint32_t adjustedFrameNumber = frameNumber + timeOffset;
        const uint32_t segmentIndex = adjustedFrameNumber / cycleTimeMs;
        const uint32_t elapsedWithinSegment = adjustedFrameNumber % cycleTimeMs;
        const uint16_t segmentProgress = EffectsHelper::scaleRatioToU16(elapsedWithinSegment, cycleTimeMs);

        const uint16_t startLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex, maxBlend);
        const uint16_t endLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex + 1U, maxBlend);
        return EffectsHelper::interpolateUnitU16(startLevel, endLevel, segmentProgress);
    }

    [[nodiscard]] static uint16_t computePixelBlendLevel(const std::size_t pixelIndex, const std::size_t pixelCount,
                                                         const uint32_t frameNumber, const std::size_t envelopeCount,
                                                         const uint32_t cycleTimeMs, const uint16_t maxBlend)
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
        const uint16_t fraction = EffectsHelper::scaleRatioToU16(remainder, denominator);
        const uint16_t leftLevel = computeEnvelopeBlendLevel(leftIndex, frameNumber, cycleTimeMs, maxBlend);
        const uint16_t rightLevel = computeEnvelopeBlendLevel(leftIndex + 1U, frameNumber, cycleTimeMs, maxBlend);
        return EffectsHelper::interpolateUnitU16(leftLevel, rightLevel, fraction);
    }

    [[nodiscard]] static Color blendColor(const Color& foreground, const Color& background, const uint16_t progress)
    {
        return Color{
            EffectsHelper::interpolateUnitU16(foreground['R'], background['R'], progress),
            EffectsHelper::interpolateUnitU16(foreground['G'], background['G'], progress),
            EffectsHelper::interpolateUnitU16(foreground['B'], background['B'], progress),
            EffectsHelper::interpolateUnitU16(foreground['C'], background['C'], progress),
            EffectsHelper::interpolateUnitU16(foreground['W'], background['W'], progress),
        };
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render