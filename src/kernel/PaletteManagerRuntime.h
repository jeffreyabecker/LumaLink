#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "config/PaletteConfig.h"
#include "kernel/PaletteRuntime.h"

namespace PicoLED::detail::palette_manager
{

struct RuntimeBuildResult
{
    std::vector<PaletteDefinitionConfig> resolvedDefinitions;
    std::vector<ResolvedPalette> resolvedPalettes;
    std::unordered_map<std::string, std::size_t> resolvedPaletteIndexById;

    struct GeneratorBinding
    {
        std::unique_ptr<RuntimePaletteInterface> palette;
        uint8_t updateStep = 0;
    };

    std::unordered_map<std::string, GeneratorBinding> generatorsByPaletteId;
};

[[nodiscard]] std::span<const std::string> supportedGeneratorIds();

[[nodiscard]] std::vector<GradientStop> copyStops(RuntimePaletteInterface::StopsView stops,
                                                  bool normalizeGeneratorStops);

[[nodiscard]] RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteDefinitionConfig& definition);

[[nodiscard]] bool buildRuntimeState(const std::vector<PaletteDefinitionConfig>& sourcePalettes, bool allowPartial,
                                     RuntimeBuildResult& result);

} // namespace PicoLED::detail::palette_manager