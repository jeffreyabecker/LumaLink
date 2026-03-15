#include "render/PaletteGeneratorRegistry.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <limits>

#include "colors/palette/Generators.h"
#include "colors/palette/Sampling.h"
#include "config/PaletteConfig.h"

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

[[nodiscard]] bool tryParseUint64(const std::string_view text, uint64_t& value)
{
    if (text.empty())
    {
        return false;
    }

    char* end = nullptr;
    errno = 0;
    const std::string input(text);
    const unsigned long long candidate = std::strtoull(input.c_str(), &end, 10);
    if (errno != 0 || end != input.c_str() + input.size())
    {
        return false;
    }

    value = static_cast<uint64_t>(candidate);
    return true;
}

[[nodiscard]] bool tryParseFloatValue(const std::string_view text, float& value)
{
    if (text.empty())
    {
        return false;
    }

    char* end = nullptr;
    errno = 0;
    const std::string input(text);
    const float candidate = std::strtof(input.c_str(), &end);
    if (errno != 0 || end != input.c_str() + input.size() || !std::isfinite(candidate))
    {
        return false;
    }

    value = candidate;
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

[[nodiscard]] bool validateIntegerRange(const std::string_view value, const std::string_view minimumValue,
                                        const std::string_view maximumValue)
{
    uint64_t candidate = 0;
    uint64_t minimum = 0;
    uint64_t maximum = 0;
    return tryParseUint64(value, candidate) && tryParseUint64(minimumValue, minimum) &&
           tryParseUint64(maximumValue, maximum) && candidate >= minimum && candidate <= maximum;
}

[[nodiscard]] bool validateFloatRange(const std::string_view value, const std::string_view minimumValue,
                                      const std::string_view maximumValue)
{
    float candidate = 0.0f;
    float minimum = 0.0f;
    float maximum = 0.0f;
    return tryParseFloatValue(value, candidate) && tryParseFloatValue(minimumValue, minimum) &&
           tryParseFloatValue(maximumValue, maximum) && candidate >= minimum && candidate <= maximum;
}

[[nodiscard]] const PaletteGeneratorParameterDescriptor*
findParameterDescriptor(const PaletteGeneratorDescriptor& generator, const std::string_view key)
{
    for (const PaletteGeneratorParameterDescriptor& parameter : generator.parameters)
    {
        if (parameter.key == key)
        {
            return &parameter;
        }
    }

    return nullptr;
}

[[nodiscard]] bool validateGeneratorParameterValue(const PaletteGeneratorParameterDescriptor& descriptor,
                                                   const std::string_view value)
{
    if (descriptor.valueType == "integer" || descriptor.valueType == "uint32")
    {
        return validateIntegerRange(value, descriptor.minimumValue, descriptor.maximumValue);
    }

    if (descriptor.valueType == "float")
    {
        return validateFloatRange(value, descriptor.minimumValue, descriptor.maximumValue);
    }

    return false;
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

    auto rainbow = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<Color>>();
    rainbow->setStopCount(stopCount);
    palette = std::move(rainbow);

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
    auto randomSmooth = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<Color>>();
    randomSmooth->setStopCount(stopCount);
    randomSmooth->setSeed(seed);
    randomSmooth->setProgressStep(static_cast<uint8_t>(progressStep));
    palette = std::move(randomSmooth);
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
    auto randomCycle = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<Color>>();
    randomCycle->setStopCount(stopCount);
    randomCycle->setSeed(seed);
    randomCycle->setCycleStep(static_cast<uint8_t>(cycleStep));
    palette = std::move(randomCycle);
    return palette != nullptr;
}

static constexpr std::array<PaletteGeneratorParameterDescriptor, 5> RainbowParameters{{
    {.key = "stopCount",
     .valueType = "integer",
     .required = false,
     .defaultValue = "16",
     .minimumValue = "2",
     .maximumValue = "64"},
    {.key = "saturation",
     .valueType = "float",
     .required = false,
     .defaultValue = "1.0",
     .minimumValue = "0.0",
     .maximumValue = "1.0"},
    {.key = "brightness",
     .valueType = "float",
     .required = false,
     .defaultValue = "1.0",
     .minimumValue = "0.0",
     .maximumValue = "1.0"},
    {.key = "hueOffset",
     .valueType = "integer",
     .required = false,
     .defaultValue = "0",
     .minimumValue = "0",
     .maximumValue = "255"},
    {.key = "updateStep",
     .valueType = "integer",
     .required = false,
     .defaultValue = "1",
     .minimumValue = "0",
     .maximumValue = "255"},
}};

static constexpr std::array<PaletteGeneratorParameterDescriptor, 1> TemporalRainbowParameters{{
    {.key = "updateStep",
     .valueType = "integer",
     .required = false,
     .defaultValue = "1",
     .minimumValue = "0",
     .maximumValue = "255"},
}};

static constexpr std::array<PaletteGeneratorParameterDescriptor, 3> RandomSmoothParameters{{
    {.key = "stopCount",
     .valueType = "integer",
     .required = false,
     .defaultValue = "8",
     .minimumValue = "2",
     .maximumValue = "64"},
    {.key = "seed",
     .valueType = "uint32",
     .required = false,
     .defaultValue = "3237998097",
     .minimumValue = "0",
     .maximumValue = "4294967295"},
    {.key = "progressStep",
     .valueType = "integer",
     .required = false,
     .defaultValue = "12",
     .minimumValue = "1",
     .maximumValue = "255"},
}};

static constexpr std::array<PaletteGeneratorParameterDescriptor, 3> RandomCycleParameters{{
    {.key = "stopCount",
     .valueType = "integer",
     .required = false,
     .defaultValue = "8",
     .minimumValue = "2",
     .maximumValue = "64"},
    {.key = "seed",
     .valueType = "uint32",
     .required = false,
     .defaultValue = "324508639",
     .minimumValue = "0",
     .maximumValue = "4294967295"},
    {.key = "cycleStep",
     .valueType = "integer",
     .required = false,
     .defaultValue = "8",
     .minimumValue = "1",
     .maximumValue = "255"},
}};

static constexpr std::array<PaletteGeneratorDescriptor, 4> GeneratorDescriptors{{
    {.id = "lw.rainbow",
     .displayName = "Rainbow",
     .parameters = std::span<const PaletteGeneratorParameterDescriptor>(RainbowParameters)},
    {.id = "lw.temporal-rainbow",
     .displayName = "Temporal Rainbow",
     .parameters = std::span<const PaletteGeneratorParameterDescriptor>(TemporalRainbowParameters)},
    {.id = "lw.random-smooth",
     .displayName = "Random Smooth",
     .parameters = std::span<const PaletteGeneratorParameterDescriptor>(RandomSmoothParameters)},
    {.id = "lw.random-cycle",
     .displayName = "Random Cycle",
     .parameters = std::span<const PaletteGeneratorParameterDescriptor>(RandomCycleParameters)},
}};

} // namespace

std::span<const PaletteGeneratorDescriptor> paletteGeneratorDescriptors()
{
    return std::span<const PaletteGeneratorDescriptor>(GeneratorDescriptors.data(), GeneratorDescriptors.size());
}

const PaletteGeneratorDescriptor* findPaletteGeneratorDescriptor(const std::string_view generatorId)
{
    for (const PaletteGeneratorDescriptor& descriptor : GeneratorDescriptors)
    {
        if (descriptor.id == generatorId)
        {
            return &descriptor;
        }
    }

    return nullptr;
}

bool validatePaletteGeneratorSource(const PaletteSourceConfig& source)
{
    const PaletteGeneratorDescriptor* generator = findPaletteGeneratorDescriptor(source.generatorId);
    if (generator == nullptr)
    {
        return false;
    }

    for (const PaletteGeneratorParameterDescriptor& parameter : generator->parameters)
    {
        if (parameter.required && !source.params.contains(std::string(parameter.key)))
        {
            return false;
        }
    }

    for (const auto& [key, value] : source.params)
    {
        const PaletteGeneratorParameterDescriptor* parameter = findParameterDescriptor(*generator, key);
        if (parameter == nullptr)
        {
            continue;
        }

        if (!validateGeneratorParameterValue(*parameter, value))
        {
            return false;
        }
    }

    return true;
}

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

RuntimePaletteHandle buildPaletteGeneratorRuntime(const PaletteSourceConfig& source)
{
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

} // namespace PicoLED