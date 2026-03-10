#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "render/PaletteSampling.h"
#include "render/RenderPipeline.h"

namespace PicoLED::Render
{

class PaletteFillRenderer : public IRenderFrameRenderer
{
  public:
    PaletteFillRenderer(std::string_view outputKey, std::string_view paletteId, const uint32_t frameIntervalMs = 16)
        : outputKey_(outputKey), binding_(paletteId), frameIntervalMs_(frameIntervalMs)
    {
    }

    [[nodiscard]] uint32_t frameIntervalMs() const override { return frameIntervalMs_; }

    void setSelectedPaletteId(std::string_view paletteId) { binding_.setSelectedPaletteId(paletteId); }

    [[nodiscard]] std::string_view selectedPaletteId() const { return binding_.selectedPaletteId(); }

    [[nodiscard]] std::string_view resolvedPaletteId() const { return binding_.resolvedPaletteId(); }

    [[nodiscard]] bool usingFallback() const { return binding_.usingFallback(); }

    void renderFrame(OutputManager& outputManager, PaletteManager& paletteManager, uint32_t) override
    {
        const OutputSurfaceMapping* mapping = findMapping(outputManager);
        if (mapping == nullptr || mapping->logicalLength == 0)
        {
            return;
        }

        auto pixels = outputManager.pixelsForOutputRange(outputKey_, 0, mapping->logicalLength);
        if (!pixels.has_value())
        {
            return;
        }

        resizeIndexes(mapping->logicalLength);
        (void)sampleBoundPalette(binding_, paletteManager, paletteIndexes_, *pixels);
    }

  private:
    [[nodiscard]] const OutputSurfaceMapping* findMapping(const OutputManager& outputManager) const
    {
        for (const OutputSurfaceMapping& mapping : outputManager.mappings())
        {
            if (mapping.key == outputKey_)
            {
                return &mapping;
            }
        }

        return nullptr;
    }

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

    std::string outputKey_{};
    PaletteBinding binding_{};
    uint32_t frameIntervalMs_ = 16;
    std::vector<std::size_t> paletteIndexes_{};
};

} // namespace PicoLED::Render