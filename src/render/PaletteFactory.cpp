#include "render/PaletteFactory.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "colors/palette/Generators.h"

namespace PicoLED
{

namespace
{

static constexpr std::string_view FallbackPaletteId = "fallback";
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
    palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<Color>>(stopCount, saturation, brightness,
                                                                                     static_cast<uint8_t>(hueOffset));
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
    palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<Color>>(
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
    palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<Color>>(
        stopCount, seed, static_cast<uint8_t>(cycleStep));
    return palette != nullptr;
}

} // namespace

std::span<const std::string> supportedGeneratorIds()
{
    return std::span<const std::string>(SupportedGeneratorIds.data(), SupportedGeneratorIds.size());
}

RuntimePaletteHandle resolvePalette(std::span<const PaletteDefinitionConfig> palettes, std::string_view paletteId)
{
    if (palettes.empty())
    {
        return nullptr;
    }

    const PaletteDefinitionConfig* fallback = &palettes.front();
    const PaletteDefinitionConfig* selected = nullptr;

    for (const PaletteDefinitionConfig& palette : palettes)
    {
        if (palette.id == FallbackPaletteId)
        {
            fallback = &palette;
        }

        if (palette.id == paletteId)
        {
            selected = &palette;
        }
    }

    return buildRuntimePaletteFromDefinition(selected == nullptr ? *fallback : *selected);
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

} // namespace PicoLED