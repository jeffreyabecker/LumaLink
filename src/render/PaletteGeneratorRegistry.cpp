#include "render/PaletteGeneratorRegistry.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>

#include "config/PaletteConfig.h"

namespace PicoLED
{

namespace
{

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

} // namespace PicoLED