#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "kernel/PaletteManager.h"

namespace PicoLED::Render
{

using RuntimePalette = lw::colors::palettes::Palette<PaletteRuntimeColor>;

class PaletteBinding
{
  public:
    PaletteBinding() = default;
    explicit PaletteBinding(std::string_view selectedPaletteId) : selectedPaletteId_(selectedPaletteId) {}

    void setSelectedPaletteId(std::string_view paletteId)
    {
        selectedPaletteId_ = std::string(paletteId);
        resolvedPaletteId_.clear();
        lastResolvedPaletteVersion_ = 0;
        usingFallback_ = false;
    }

    [[nodiscard]] std::string_view selectedPaletteId() const { return selectedPaletteId_; }

    [[nodiscard]] std::string_view resolvedPaletteId() const { return resolvedPaletteId_; }

    [[nodiscard]] bool usingFallback() const { return usingFallback_; }

    [[nodiscard]] uint64_t lastResolvedPaletteVersion() const { return lastResolvedPaletteVersion_; }

    bool sync(const PaletteManager& paletteManager)
    {
        const uint64_t currentVersion = paletteManager.resolvedPaletteVersion();
        if (lastResolvedPaletteVersion_ == currentVersion && !resolvedPaletteId_.empty())
        {
            return false;
        }

        const std::string previousResolvedPaletteId = resolvedPaletteId_;
        const bool previousUsingFallback = usingFallback_;

        if (const ResolvedPalette* requested = paletteManager.findResolvedPalette(selectedPaletteId_))
        {
            resolvedPaletteId_ = requested->id;
            usingFallback_ = false;
        }
        else
        {
            const ResolvedPalette& fallback = paletteManager.resolveResolvedPalette(selectedPaletteId_);
            resolvedPaletteId_ = fallback.id;
            usingFallback_ = true;
        }

        lastResolvedPaletteVersion_ = currentVersion;

        return previousResolvedPaletteId != resolvedPaletteId_ || previousUsingFallback != usingFallback_;
    }

    const ResolvedPalette& resolve(const PaletteManager& paletteManager)
    {
        sync(paletteManager);
        return paletteManager.resolveResolvedPalette(resolvedPaletteId_);
    }

  private:
    std::string selectedPaletteId_{};
    std::string resolvedPaletteId_{};
    uint64_t lastResolvedPaletteVersion_ = 0;
    bool usingFallback_ = false;
};

[[nodiscard]] inline RuntimePalette makeRuntimePalette(const ResolvedPalette& palette)
{
    RuntimePalette::StorageType stops;
    stops.reserve(palette.stops.size());

    for (const GradientStop& stop : palette.stops)
    {
        stops.push_back(lw::colors::palettes::PaletteStop<PaletteRuntimeColor>{stop.position, stop.color});
    }

    return RuntimePalette(std::move(stops));
}

template <typename TIndexRange, typename TOutputRange>
std::size_t sampleResolvedPalette(const ResolvedPalette& palette, TIndexRange&& paletteIndexes,
                                  TOutputRange&& outputColors)
{
    const RuntimePalette runtimePalette = makeRuntimePalette(palette);
    return lw::colors::palettes::samplePalette(runtimePalette, std::forward<TIndexRange>(paletteIndexes),
                                               std::forward<TOutputRange>(outputColors));
}

template <typename TOutputRange>
std::size_t sampleResolvedPalette(const ResolvedPalette& palette, const std::size_t firstPaletteIndex,
                                  TOutputRange&& outputColors)
{
    const RuntimePalette runtimePalette = makeRuntimePalette(palette);
    return lw::colors::palettes::samplePalette(runtimePalette, firstPaletteIndex,
                                               std::forward<TOutputRange>(outputColors));
}

template <typename TIndexRange, typename TOutputRange>
std::size_t samplePaletteById(const PaletteManager& paletteManager, std::string_view paletteId,
                              TIndexRange&& paletteIndexes, TOutputRange&& outputColors)
{
    return sampleResolvedPalette(paletteManager.resolveResolvedPalette(paletteId),
                                 std::forward<TIndexRange>(paletteIndexes), std::forward<TOutputRange>(outputColors));
}

template <typename TOutputRange>
std::size_t samplePaletteById(const PaletteManager& paletteManager, std::string_view paletteId,
                              const std::size_t firstPaletteIndex, TOutputRange&& outputColors)
{
    return sampleResolvedPalette(paletteManager.resolveResolvedPalette(paletteId), firstPaletteIndex,
                                 std::forward<TOutputRange>(outputColors));
}

template <typename TIndexRange, typename TOutputRange>
std::size_t sampleBoundPalette(PaletteBinding& binding, const PaletteManager& paletteManager,
                               TIndexRange&& paletteIndexes, TOutputRange&& outputColors)
{
    return sampleResolvedPalette(binding.resolve(paletteManager), std::forward<TIndexRange>(paletteIndexes),
                                 std::forward<TOutputRange>(outputColors));
}

template <typename TOutputRange>
std::size_t sampleBoundPalette(PaletteBinding& binding, const PaletteManager& paletteManager,
                               const std::size_t firstPaletteIndex, TOutputRange&& outputColors)
{
    return sampleResolvedPalette(binding.resolve(paletteManager), firstPaletteIndex,
                                 std::forward<TOutputRange>(outputColors));
}

} // namespace PicoLED::Render