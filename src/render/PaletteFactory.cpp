#include "render/PaletteFactory.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdlib>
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
        : RuntimePaletteInterface(palette != nullptr ? palette->typeCode() : 0U), palette_(std::move(palette)),
          defaultUpdateStep_(defaultUpdateStep)
    {
    }

    [[nodiscard]] StopsView stops() const override { return palette_->stops(); }

    void update(const uint32_t step) override
    {
        const uint32_t effectiveStep = step * static_cast<uint32_t>(defaultUpdateStep_);
        palette_->update(effectiveStep);
    }

    void syncTo(RuntimePaletteInterface* that) override
    {
        if (that == nullptr || palette_ == nullptr)
        {
            return;
        }

        if (auto* steppedPalette = dynamic_cast<SteppedPalette*>(that))
        {
            palette_->syncTo(steppedPalette->palette_.get());
            steppedPalette->defaultUpdateStep_ = defaultUpdateStep_;
            return;
        }

        palette_->syncTo(that);
    }

    void setDefaultUpdateStep(const uint8_t defaultUpdateStep)
    {
        defaultUpdateStep_ = std::max<uint8_t>(defaultUpdateStep, 1u);
    }

    [[nodiscard]] RuntimePaletteInterface* innerPalette() { return palette_.get(); }

  private:
    RuntimePaletteHandle palette_{};
    uint8_t defaultUpdateStep_ = 1;
};

[[nodiscard]] bool tryParseUint32(const std::string& text, uint32_t& value)
{
    if (text.empty())
    {
        return false;
    }

    errno = 0;
    char* end = nullptr;
    const unsigned long long candidate = std::strtoull(text.c_str(), &end, 10);
    if (errno != 0 || end != text.c_str() + text.size() || candidate > std::numeric_limits<uint32_t>::max())
    {
        return false;
    }

    value = static_cast<uint32_t>(candidate);
    return true;
}

[[nodiscard]] bool tryParseFloat(const std::string& text, float& value)
{
    if (text.empty())
    {
        return false;
    }

    errno = 0;
    char* end = nullptr;
    const float candidate = std::strtof(text.c_str(), &end);
    if (errno != 0 || end != text.c_str() + text.size() || !std::isfinite(candidate))
    {
        return false;
    }

    value = candidate;
    return true;
}

[[nodiscard]] bool tryReadUintParam(const PaletteSourceConfig& source, const char* key, const uint32_t defaultValue,
                                    const uint32_t minimum, const uint32_t maximum, uint32_t& value)
{
    const auto iterator = source.params.find(key);
    if (iterator == source.params.end())
    {
        value = defaultValue;
        return true;
    }

    uint32_t candidate = 0;
    if (!tryParseUint32(iterator->second, candidate))
    {
        return false;
    }

    if (candidate < minimum || candidate > maximum)
    {
        return false;
    }

    value = candidate;
    return true;
}

[[nodiscard]] bool tryReadExplicitUintParam(const PaletteSourceConfig& source, const char* key, const uint32_t minimum,
                                            const uint32_t maximum, uint32_t& value)
{
    const auto iterator = source.params.find(key);
    if (iterator == source.params.end())
    {
        return true;
    }

    uint32_t candidate = 0;
    if (!tryParseUint32(iterator->second, candidate) || candidate < minimum || candidate > maximum)
    {
        return false;
    }

    value = candidate;
    return true;
}

[[nodiscard]] bool tryReadExplicitFloatParam(const PaletteSourceConfig& source, const char* key, const float minimum,
                                             const float maximum, float& value)
{
    const auto iterator = source.params.find(key);
    if (iterator == source.params.end())
    {
        return true;
    }

    float candidate = 0.0f;
    if (!tryParseFloat(iterator->second, candidate) || candidate < minimum || candidate > maximum)
    {
        return false;
    }

    value = candidate;
    return true;
}

[[nodiscard]] bool tryReadRainbowConstructionParams(const PaletteSourceConfig& source, uint32_t& stopCount)
{
    return tryReadUintParam(source, "stopCount", 16, GeneratorMinimumStopCount, GeneratorMaximumStopCount, stopCount);
}

[[nodiscard]] bool tryReadRandomSmoothConstructionParams(const PaletteSourceConfig& source, uint32_t& stopCount,
                                                         uint32_t& seed)
{
    return tryReadUintParam(source, "stopCount", 8, GeneratorMinimumStopCount, GeneratorMaximumStopCount, stopCount) &&
           tryReadUintParam(source, "seed", RandomSmoothDefaultSeed, 0, std::numeric_limits<uint32_t>::max(), seed);
}

[[nodiscard]] bool tryReadRandomCycleConstructionParams(const PaletteSourceConfig& source, uint32_t& stopCount,
                                                        uint32_t& seed)
{
    return tryReadUintParam(source, "stopCount", 8, GeneratorMinimumStopCount, GeneratorMaximumStopCount, stopCount) &&
           tryReadUintParam(source, "seed", RandomCycleDefaultSeed, 0, std::numeric_limits<uint32_t>::max(), seed);
}

[[nodiscard]] bool tryCreateRainbowPalette(const PaletteSourceConfig& source,
                                           std::unique_ptr<RuntimePaletteInterface>& palette, uint8_t& updateStep)
{
    uint32_t stopCount = 16;
    if (!tryReadRainbowConstructionParams(source, stopCount))
    {
        return false;
    }

    palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<Color>>(stopCount);

    uint32_t parsedUpdateStep = 1;

    if (!tryReadUintParam(source, "updateStep", 1, 0, 255, parsedUpdateStep))
    {
        return false;
    }

    updateStep = static_cast<uint8_t>(parsedUpdateStep);
    return palette != nullptr && source.applyPaletteParams(source.generatorId, palette);
}

[[nodiscard]] bool tryCreateTemporalRainbowPalette(const PaletteSourceConfig& source,
                                                   std::unique_ptr<RuntimePaletteInterface>& palette,
                                                   uint8_t& updateStep)
{
    uint32_t parsedUpdateStep = 1;

    if (!tryReadUintParam(source, "updateStep", 1, 0, 255, parsedUpdateStep))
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
    uint32_t stopCount = 8;
    uint32_t seed = RandomSmoothDefaultSeed;
    uint32_t progressStep = 12;

    if (!tryReadRandomSmoothConstructionParams(source, stopCount, seed) ||
        !tryReadUintParam(source, "progressStep", 12, 1, 255, progressStep))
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
    uint32_t stopCount = 8;
    uint32_t seed = RandomCycleDefaultSeed;
    uint32_t cycleStep = 8;

    if (!tryReadRandomCycleConstructionParams(source, stopCount, seed) ||
        !tryReadUintParam(source, "cycleStep", 8, 1, 255, cycleStep))
    {
        return false;
    }

    updateStep = static_cast<uint8_t>(cycleStep);
    palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<Color>>(
        stopCount, seed, static_cast<uint8_t>(cycleStep));
    return palette != nullptr;
}

} // namespace

bool PaletteSourceConfig::applyPaletteParams(const std::string& generatorId, RuntimePaletteHandle& palette) const
{
    RuntimePaletteInterface* runtimePalette = palette.get();
    SteppedPalette* steppedPalette = dynamic_cast<SteppedPalette*>(runtimePalette);
    if (steppedPalette != nullptr)
    {
        runtimePalette = steppedPalette->innerPalette();
    }

    if (generatorId == "lw.rainbow")
    {
        auto* rainbow = dynamic_cast<lw::colors::palettes::RainbowPaletteGenerator<Color>*>(runtimePalette);
        if (rainbow == nullptr)
        {
            return false;
        }

        float saturation = 0.0f;
        if (tryReadExplicitFloatParam(*this, "saturation", 0.0f, 1.0f, saturation))
        {
            if (params.contains("saturation"))
            {
                rainbow->setSaturation(saturation);
            }
        }
        else
        {
            return false;
        }

        float brightness = 0.0f;
        if (tryReadExplicitFloatParam(*this, "brightness", 0.0f, 1.0f, brightness))
        {
            if (params.contains("brightness"))
            {
                rainbow->setBrightness(brightness);
            }
        }
        else
        {
            return false;
        }

        uint32_t hueOffset = 0;
        if (tryReadExplicitUintParam(*this, "hueOffset", 0, 255, hueOffset))
        {
            if (params.contains("hueOffset"))
            {
                rainbow->setHueOffset(static_cast<uint8_t>(hueOffset));
            }
        }
        else
        {
            return false;
        }

        uint32_t updateStep = 0;
        if (tryReadExplicitUintParam(*this, "updateStep", 0, 255, updateStep))
        {
            if (params.contains("updateStep") && steppedPalette != nullptr)
            {
                steppedPalette->setDefaultUpdateStep(static_cast<uint8_t>(updateStep));
            }
        }
        else
        {
            return false;
        }

        return true;
    }

    if (generatorId == "lw.temporal-rainbow")
    {
        if (dynamic_cast<lw::colors::palettes::TemporalRainbowPaletteGenerator<Color>*>(runtimePalette) == nullptr)
        {
            return false;
        }

        uint32_t updateStep = 0;
        if (!tryReadExplicitUintParam(*this, "updateStep", 0, 255, updateStep))
        {
            return false;
        }

        if (params.contains("updateStep") && steppedPalette != nullptr)
        {
            steppedPalette->setDefaultUpdateStep(static_cast<uint8_t>(updateStep));
        }

        return true;
    }

    if (generatorId == "lw.random-smooth")
    {
        auto* randomSmooth = dynamic_cast<lw::colors::palettes::RandomSmoothPaletteGenerator<Color>*>(runtimePalette);
        if (randomSmooth == nullptr)
        {
            return false;
        }

        uint32_t seed = 0;
        if (!tryReadExplicitUintParam(*this, "seed", 0, std::numeric_limits<uint32_t>::max(), seed))
        {
            return false;
        }

        if (params.contains("seed"))
        {
            randomSmooth->setSeed(seed);
        }

        uint32_t progressStep = 0;
        if (!tryReadExplicitUintParam(*this, "progressStep", 1, 255, progressStep))
        {
            return false;
        }

        if (params.contains("progressStep") && steppedPalette != nullptr)
        {
            steppedPalette->setDefaultUpdateStep(static_cast<uint8_t>(progressStep));
        }

        return true;
    }

    if (generatorId == "lw.random-cycle")
    {
        auto* randomCycle = dynamic_cast<lw::colors::palettes::RandomCyclePaletteGenerator<Color>*>(runtimePalette);
        if (randomCycle == nullptr)
        {
            return false;
        }

        uint32_t seed = 0;
        if (!tryReadExplicitUintParam(*this, "seed", 0, std::numeric_limits<uint32_t>::max(), seed))
        {
            return false;
        }

        if (params.contains("seed"))
        {
            randomCycle->setSeed(seed);
        }

        uint32_t cycleStep = 0;
        if (!tryReadExplicitUintParam(*this, "cycleStep", 1, 255, cycleStep))
        {
            return false;
        }

        if (params.contains("cycleStep") && steppedPalette != nullptr)
        {
            steppedPalette->setDefaultUpdateStep(static_cast<uint8_t>(cycleStep));
        }

        return true;
    }

    return false;
}

RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteSourceConfig& source)
{
    if (source.kind == PaletteSourceKind::Stops)
    {
        const RuntimePalette palette = RuntimePalette::parse(source.stops.c_str());
        if (palette.stops().empty())
        {
            return nullptr;
        }

        return std::make_unique<RuntimePalette>(palette);
    }

    if (source.generatorId.empty())
    {
        return nullptr;
    }

    RuntimePaletteHandle generator;
    uint8_t updateStep = 0;
    bool created = false;

    if (source.generatorId == "lw.rainbow")
    {
        created = tryCreateRainbowPalette(source, generator, updateStep);
    }
    else if (source.generatorId == "lw.temporal-rainbow")
    {
        created = tryCreateTemporalRainbowPalette(source, generator, updateStep);
    }
    else if (source.generatorId == "lw.random-smooth")
    {
        created = tryCreateRandomSmoothPalette(source, generator, updateStep);
    }
    else if (source.generatorId == "lw.random-cycle")
    {
        created = tryCreateRandomCyclePalette(source, generator, updateStep);
    }

    if (!created || !generator)
    {
        return nullptr;
    }

    return std::make_unique<SteppedPalette>(std::move(generator), std::max<uint8_t>(updateStep, 1u));
}

RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteDefinitionConfig& definition)
{
    return buildRuntimePaletteFromDefinition(definition.source);
}

} // namespace PicoLED