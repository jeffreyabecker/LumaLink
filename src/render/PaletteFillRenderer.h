#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "colors/palette/Sampling.h"
#include "kernel/PaletteRuntime.h"
#include "render/RenderPipeline.h"

namespace PicoLED::Render
{

class PaletteFillRenderer : public IRenderFrameRenderer
{
  public:
    PaletteFillRenderer(SegmentBinding segment, PaletteManager& paletteManager, std::string_view paletteId,
                        const uint32_t frameIntervalMs = 16)
        : segment_(std::move(segment)), paletteManager_(paletteManager), binding_(paletteId),
          frameIntervalMs_(frameIntervalMs)
    {
    }

    [[nodiscard]] uint32_t frameIntervalMs() const override { return frameIntervalMs_; }

    void setSelectedPaletteId(std::string_view paletteId) { binding_.setSelectedPaletteId(paletteId); }

    [[nodiscard]] std::string_view selectedPaletteId() const { return binding_.selectedPaletteId(); }

    [[nodiscard]] std::string_view resolvedPaletteId() const { return binding_.resolvedPaletteId(); }

    [[nodiscard]] bool usingFallback() const { return binding_.usingFallback(); }

    void renderFrame(uint32_t) override
    {
        const uint32_t segmentLength = segment_.logicalLength();
        if (segmentLength == 0)
        {
            return;
        }

        auto pixels = segment_.pixels();
        if (!pixels.has_value())
        {
            return;
        }

        resizeIndexes(segmentLength);
        RuntimePaletteInterface* palette = binding_.resolve(paletteManager_);
        if (palette == nullptr)
        {
            return;
        }

        palette->update(1);
        (void)sampleRuntimePalette(*palette, paletteIndexes_, *pixels);
    }

  private:
    class PaletteBinding
    {
      public:
        PaletteBinding() = default;
        explicit PaletteBinding(std::string_view selectedPaletteId) : selectedPaletteId_(selectedPaletteId) {}

        void setSelectedPaletteId(std::string_view paletteId)
        {
            selectedPaletteId_ = std::string(paletteId);
            resolvedPaletteId_.clear();
            palette_.reset();
            lastPaletteDefinitionVersion_ = 0;
            usingFallback_ = false;
        }

        [[nodiscard]] std::string_view selectedPaletteId() const { return selectedPaletteId_; }

        [[nodiscard]] std::string_view resolvedPaletteId() const { return resolvedPaletteId_; }

        [[nodiscard]] bool usingFallback() const { return usingFallback_; }

        RuntimePaletteInterface* resolve(const PaletteManager& paletteManager)
        {
            sync(paletteManager);
            return palette_.get();
        }

      private:
        void sync(const PaletteManager& paletteManager)
        {
            const uint64_t currentVersion = paletteManager.paletteDefinitionVersion();
            if (lastPaletteDefinitionVersion_ == currentVersion && palette_ != nullptr)
            {
                return;
            }

            const ResolvedPalette& resolved = paletteManager.resolveResolvedPalette(selectedPaletteId_);
            RuntimePaletteHandle palette = paletteManager.resolvePalette(selectedPaletteId_);
            if (!palette)
            {
                return;
            }

            resolvedPaletteId_ = resolved.id;
            usingFallback_ = (resolved.id != selectedPaletteId_);
            palette_ = std::move(palette);
            lastPaletteDefinitionVersion_ = currentVersion;
        }

        std::string selectedPaletteId_{};
        std::string resolvedPaletteId_{};
        RuntimePaletteHandle palette_{};
        uint64_t lastPaletteDefinitionVersion_ = 0;
        bool usingFallback_ = false;
    };

    void resizeIndexes(const uint32_t length)
    {
        paletteIndexes_.resize(length);
        if (length == 0)
        {
            return;
        }

        if (length == 1)
        {
            paletteIndexes_[0] = 0;
            return;
        }

        for (uint32_t index = 0; index < length; ++index)
        {
            paletteIndexes_[index] = static_cast<std::size_t>((index * 255u) / (length - 1u));
        }
    }

    [[nodiscard]] static RuntimePalette makeRuntimePalette(const RuntimePaletteInterface::StopsView stops)
    {
        RuntimePalette::StorageType runtimeStops;
        runtimeStops.reserve(stops.size());

        for (std::size_t index = 0; index < stops.size(); ++index)
        {
            runtimeStops.push_back(
                lw::colors::palettes::PaletteStop<PaletteRuntimeColor>{stops[index].index, stops[index].color});
        }

        return RuntimePalette(std::move(runtimeStops));
    }

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<PaletteRuntimeColor> defaultSampleOptions()
    {
        return {};
    }

    [[nodiscard]] static std::size_t sampleRuntimePalette(const RuntimePaletteInterface& palette,
                                                          const std::vector<std::size_t>& paletteIndexes,
                                                          lw::PixelView<OutputSurfaceColor> outputColors)
    {
        const RuntimePalette runtimePalette = makeRuntimePalette(palette.stops());
        return lw::colors::palettes::samplePalette(runtimePalette, paletteIndexes, outputColors,
                                                   defaultSampleOptions());
    }

    SegmentBinding segment_{};
    PaletteManager& paletteManager_;
    PaletteBinding binding_{};
    uint32_t frameIntervalMs_ = 16;
    std::vector<std::size_t> paletteIndexes_{};
};

} // namespace PicoLED::Render