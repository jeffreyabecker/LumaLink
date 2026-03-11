#include "kernel/PaletteManagerRuntime.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>

#include "colors/palette/Generators.h"

namespace PicoLED::detail::palette_manager
{

namespace
{

static constexpr std::size_t GeneratorMinimumStopCount = 2;
static constexpr std::size_t GeneratorMaximumStopCount = 64;
static constexpr uint32_t RandomSmoothDefaultSeed = 0xC0FFEE11u;
static constexpr uint32_t RandomCycleDefaultSeed = 0x13579BDFu;
static const std::array<std::string, 3> SupportedGeneratorIds{
    "lw.rainbow",
    "lw.random-smooth",
    "lw.random-cycle",
};

class SteppedPalette final : public RuntimePaletteInterface
{
  public:
    SteppedPalette(RuntimePaletteHandle palette, const uint8_t defaultUpdateStep)
        : palette_(std::move(palette)), defaultUpdateStep_(defaultUpdateStep)
    {
    }

    [[nodiscard]] StopsView stops() const override { return palette_->stops(); }

    void update(const uint8_t step) override
    {
        if (step == 0)
        {
            palette_->update(0);
            return;
        }

        const uint16_t effectiveStep = static_cast<uint16_t>(step) * static_cast<uint16_t>(defaultUpdateStep_);
        palette_->update(static_cast<uint8_t>(std::min<uint16_t>(effectiveStep, 255u)));
    }

  private:
    RuntimePaletteHandle palette_{};
    uint8_t defaultUpdateStep_ = 1;
};

[[nodiscard]] bool tryReadUintParam(const JsonObjectConst& params, const char* key, const uint32_t defaultValue,
                                    const uint32_t minimum, const uint32_t maximum, uint32_t& value)
{
    JsonVariantConst jsonValue = params[key];
    const uint32_t candidate = jsonValue.isNull() ? defaultValue : (jsonValue | defaultValue);
    if (candidate < minimum || candidate > maximum)
    {
        return false;
    }

    value = candidate;
    return true;
}

[[nodiscard]] bool tryReadFloatParam(const JsonObjectConst& params, const char* key, const float defaultValue,
                                     const float minimum, const float maximum, float& value)
{
    JsonVariantConst jsonValue = params[key];
    const float candidate = jsonValue.isNull() ? defaultValue : (jsonValue | defaultValue);
    if (!std::isfinite(candidate) || candidate < minimum || candidate > maximum)
    {
        return false;
    }

    value = candidate;
    return true;
}

[[nodiscard]] bool tryCreateRainbowPalette(const PaletteSourceConfig& source,
                                           std::unique_ptr<RuntimePaletteInterface>& palette, uint8_t& updateStep)
{
    JsonDocument paramsDocument;
    if (deserializeJson(paramsDocument, source.paramsJson.c_str()) || !paramsDocument.is<JsonObjectConst>())
    {
        return false;
    }

    JsonObjectConst params = paramsDocument.as<JsonObjectConst>();

    uint32_t stopCount = 16;
    uint32_t hueOffset = 0;
    uint32_t parsedUpdateStep = 1;
    float saturation = 1.0f;
    float brightness = 1.0f;

    if (!tryReadUintParam(params, "stopCount", 16, GeneratorMinimumStopCount, GeneratorMaximumStopCount, stopCount) ||
        !tryReadFloatParam(params, "saturation", 1.0f, 0.0f, 1.0f, saturation) ||
        !tryReadFloatParam(params, "brightness", 1.0f, 0.0f, 1.0f, brightness) ||
        !tryReadUintParam(params, "hueOffset", 0, 0, 255, hueOffset) ||
        !tryReadUintParam(params, "updateStep", 1, 0, 255, parsedUpdateStep))
    {
        return false;
    }

    updateStep = static_cast<uint8_t>(parsedUpdateStep);
    palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<PaletteRuntimeColor>>(
        stopCount, saturation, brightness, static_cast<uint8_t>(hueOffset));
    return palette != nullptr;
}

[[nodiscard]] bool tryCreateRandomSmoothPalette(const PaletteSourceConfig& source,
                                                std::unique_ptr<RuntimePaletteInterface>& palette, uint8_t& updateStep)
{
    JsonDocument paramsDocument;
    if (deserializeJson(paramsDocument, source.paramsJson.c_str()) || !paramsDocument.is<JsonObjectConst>())
    {
        return false;
    }

    JsonObjectConst params = paramsDocument.as<JsonObjectConst>();

    uint32_t stopCount = 8;
    uint32_t seed = RandomSmoothDefaultSeed;
    uint32_t progressStep = 12;

    if (!tryReadUintParam(params, "stopCount", 8, GeneratorMinimumStopCount, GeneratorMaximumStopCount, stopCount) ||
        !tryReadUintParam(params, "seed", RandomSmoothDefaultSeed, 0, std::numeric_limits<uint32_t>::max(), seed) ||
        !tryReadUintParam(params, "progressStep", 12, 1, 255, progressStep))
    {
        return false;
    }

    updateStep = static_cast<uint8_t>(progressStep);
    palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<PaletteRuntimeColor>>(
        stopCount, seed, static_cast<uint8_t>(progressStep));
    return palette != nullptr;
}

[[nodiscard]] bool tryCreateRandomCyclePalette(const PaletteSourceConfig& source,
                                               std::unique_ptr<RuntimePaletteInterface>& palette, uint8_t& updateStep)
{
    JsonDocument paramsDocument;
    if (deserializeJson(paramsDocument, source.paramsJson.c_str()) || !paramsDocument.is<JsonObjectConst>())
    {
        return false;
    }

    JsonObjectConst params = paramsDocument.as<JsonObjectConst>();

    uint32_t stopCount = 8;
    uint32_t seed = RandomCycleDefaultSeed;
    uint32_t cycleStep = 8;

    if (!tryReadUintParam(params, "stopCount", 8, GeneratorMinimumStopCount, GeneratorMaximumStopCount, stopCount) ||
        !tryReadUintParam(params, "seed", RandomCycleDefaultSeed, 0, std::numeric_limits<uint32_t>::max(), seed) ||
        !tryReadUintParam(params, "cycleStep", 8, 1, 255, cycleStep))
    {
        return false;
    }

    updateStep = static_cast<uint8_t>(cycleStep);
    palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<PaletteRuntimeColor>>(
        stopCount, seed, static_cast<uint8_t>(cycleStep));
    return palette != nullptr;
}

[[nodiscard]] bool tryResolvePaletteDefinition(const PaletteDefinitionConfig& definition, ResolvedPalette& resolved,
                                               RuntimeBuildResult::GeneratorBinding* generatorBinding = nullptr)
{
    resolved.id = definition.id;
    resolved.displayName = definition.displayName;
    resolved.sortOrder = definition.sortOrder;
    resolved.sourceKind = definition.source.kind;

    if (definition.source.kind == PaletteSourceKind::Stops)
    {
        const RuntimePalette palette = RuntimePalette::parse(definition.source.stops.c_str());
        if (palette.stops().empty())
        {
            return false;
        }

        resolved.sourceId = "stops";
        resolved.stops = copyStops(palette.stops(), false);
        return true;
    }

    if (definition.source.generatorId.empty())
    {
        return false;
    }

    std::unique_ptr<RuntimePaletteInterface> generator;
    uint8_t updateStep = 0;
    bool created = false;

    if (definition.source.generatorId == "lw.rainbow")
    {
        created = tryCreateRainbowPalette(definition.source, generator, updateStep);
    }
    else if (definition.source.generatorId == "lw.random-smooth")
    {
        created = tryCreateRandomSmoothPalette(definition.source, generator, updateStep);
    }
    else if (definition.source.generatorId == "lw.random-cycle")
    {
        created = tryCreateRandomCyclePalette(definition.source, generator, updateStep);
    }

    if (!created || !generator)
    {
        return false;
    }

    resolved.sourceId = definition.source.generatorId;
    resolved.stops = copyStops(generator->stops(), true);

    if (generatorBinding != nullptr)
    {
        generatorBinding->palette = std::move(generator);
        generatorBinding->updateStep = updateStep;
    }

    return true;
}

} // namespace

std::span<const std::string> supportedGeneratorIds()
{
    return std::span<const std::string>(SupportedGeneratorIds.data(), SupportedGeneratorIds.size());
}

std::vector<GradientStop> copyStops(const RuntimePaletteInterface::StopsView stops, const bool normalizeGeneratorStops)
{
    std::vector<GradientStop> result;
    result.reserve(stops.size());

    for (std::size_t index = 0; index < stops.size(); ++index)
    {
        uint8_t position = 0;
        if (normalizeGeneratorStops && stops.size() > 1)
        {
            position = static_cast<uint8_t>((index * 255u) / (stops.size() - 1u));
        }
        else
        {
            position = static_cast<uint8_t>(stops[index].index);
        }

        result.push_back(GradientStop{
            .position = position,
            .color = stops[index].color,
        });
    }

    return result;
}

RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteDefinitionConfig& definition)
{
    if (definition.source.kind == PaletteSourceKind::Stops)
    {
        const RuntimePalette palette = RuntimePalette::parse(definition.source.stops.c_str());
        if (palette.stops().empty())
        {
            return nullptr;
        }

        return std::make_unique<RuntimePalette>(palette);
    }

    if (definition.source.generatorId.empty())
    {
        return nullptr;
    }

    RuntimePaletteHandle generator;
    uint8_t updateStep = 0;
    bool created = false;

    if (definition.source.generatorId == "lw.rainbow")
    {
        created = tryCreateRainbowPalette(definition.source, generator, updateStep);
    }
    else if (definition.source.generatorId == "lw.random-smooth")
    {
        created = tryCreateRandomSmoothPalette(definition.source, generator, updateStep);
    }
    else if (definition.source.generatorId == "lw.random-cycle")
    {
        created = tryCreateRandomCyclePalette(definition.source, generator, updateStep);
    }

    if (!created || !generator)
    {
        return nullptr;
    }

    return std::make_unique<SteppedPalette>(std::move(generator), std::max<uint8_t>(updateStep, 1u));
}

bool buildRuntimeState(const std::vector<PaletteDefinitionConfig>& sourcePalettes, const bool allowPartial,
                       RuntimeBuildResult& result)
{
    result.resolvedDefinitions.clear();
    result.resolvedPalettes.clear();
    result.resolvedPaletteIndexById.clear();
    result.generatorsByPaletteId.clear();

    for (const PaletteDefinitionConfig& definition : sourcePalettes)
    {
        ResolvedPalette resolved;
        RuntimeBuildResult::GeneratorBinding generatorBinding;
        if (!tryResolvePaletteDefinition(definition, resolved, &generatorBinding))
        {
            if (!allowPartial)
            {
                return false;
            }

            continue;
        }

        result.resolvedDefinitions.push_back(definition);
        result.resolvedPaletteIndexById[resolved.id] = result.resolvedPalettes.size();
        result.resolvedPalettes.push_back(std::move(resolved));
        if (generatorBinding.palette)
        {
            result.generatorsByPaletteId.emplace(definition.id, std::move(generatorBinding));
        }
    }

    return !result.resolvedDefinitions.empty();
}

} // namespace PicoLED::detail::palette_manager