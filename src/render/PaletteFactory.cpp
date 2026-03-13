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

static constexpr std::size_t GeneratorMinimumStopCount = 2;
static constexpr std::size_t GeneratorMaximumStopCount = 64;
static constexpr uint32_t RandomSmoothDefaultSeed = 0xC0FFEE11u;
static constexpr uint32_t RandomCycleDefaultSeed = 0x13579BDFu;

class SteppedPalette final : public RuntimePaletteInterface
{
  public:
    SteppedPalette(RuntimePaletteHandle palette, const uint8_t defaultUpdateStep)
        : palette_(std::move(palette)), defaultUpdateStep_(defaultUpdateStep)
    {
    }

    [[nodiscard]] StopsView stops() const override { return palette_->stops(); }

    void update(const uint32_t step) override
    {
        if (step == 0)
        {
            palette_->update(0);
            return;
        }

        const uint32_t effectiveStep = step * static_cast<uint32_t>(defaultUpdateStep_);
        palette_->update(effectiveStep);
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

[[nodiscard]] bool tryCreateTemporalRainbowPalette(const PaletteSourceConfig& source,
                                                   std::unique_ptr<RuntimePaletteInterface>& palette,
                                                   uint8_t& updateStep)
{
    JsonDocument paramsDocument;
    if (deserializeJson(paramsDocument, source.paramsJson.c_str()) || !paramsDocument.is<JsonObjectConst>())
    {
        return false;
    }

    JsonObjectConst params = paramsDocument.as<JsonObjectConst>();

    uint32_t parsedUpdateStep = 1;

    if (!tryReadUintParam(params, "updateStep", 1, 0, 255, parsedUpdateStep))
    {
        return false;
    }

    updateStep = static_cast<uint8_t>(parsedUpdateStep);
    palette = std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<Color>>();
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
    else if (definition.source.generatorId == "lw.temporal-rainbow")
    {
        created = tryCreateTemporalRainbowPalette(definition.source, generator, updateStep);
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