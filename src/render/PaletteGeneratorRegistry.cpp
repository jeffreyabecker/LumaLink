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

  private:
    RuntimePaletteHandle palette_{};
    uint8_t defaultUpdateStep_ = 1;
};

enum class PaletteParameterConversion : uint8_t
{
    Passthrough,
    UnitFloatToColorComponent,
};

struct PaletteGeneratorParameterBinding
{
    const PaletteGeneratorParameterDescriptor* descriptor = nullptr;
    const char* internalKey = nullptr;
    PaletteParameterConversion conversion = PaletteParameterConversion::Passthrough;
    bool applyToPalette = true;
    bool applyToUpdateStep = false;
};

struct PaletteGeneratorRegistration
{
    const PaletteGeneratorDescriptor* descriptor = nullptr;
    std::span<const PaletteGeneratorParameterBinding> bindings;
    RuntimePaletteHandle (*createPalette)() = nullptr;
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

[[nodiscard]] bool tryParseFloatValue(const std::string_view text, float& value)
{
    return tryParseFloat(std::string(text), value);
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

[[nodiscard]] RuntimePaletteHandle createRainbowPalette()
{
    return std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<Color>>();
}

[[nodiscard]] RuntimePaletteHandle createTemporalRainbowPalette()
{
    return std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<Color>>();
}

[[nodiscard]] RuntimePaletteHandle createRandomSmoothPalette()
{
    return std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<Color>>();
}

[[nodiscard]] RuntimePaletteHandle createRandomCyclePalette()
{
    return std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<Color>>();
}

static constexpr std::array<PaletteGeneratorParameterDescriptor, 5> RainbowParameterDescriptors{{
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

static constexpr std::array<PaletteGeneratorParameterDescriptor, 6> TemporalRainbowParameterDescriptors{{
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
    {.key = "stepIndex",
     .valueType = "uint32",
     .required = false,
     .defaultValue = "0",
     .minimumValue = "0",
     .maximumValue = "4294967295"},
    {.key = "updateStep",
     .valueType = "integer",
     .required = false,
     .defaultValue = "1",
     .minimumValue = "0",
     .maximumValue = "255"},
}};

static constexpr std::array<PaletteGeneratorParameterDescriptor, 3> RandomSmoothParameterDescriptors{{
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

static constexpr std::array<PaletteGeneratorParameterDescriptor, 3> RandomCycleParameterDescriptors{{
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
     .parameters = std::span<const PaletteGeneratorParameterDescriptor>(RainbowParameterDescriptors)},
    {.id = "lw.temporal-rainbow",
     .displayName = "Temporal Rainbow",
     .parameters = std::span<const PaletteGeneratorParameterDescriptor>(TemporalRainbowParameterDescriptors)},
    {.id = "lw.random-smooth",
     .displayName = "Random Smooth",
     .parameters = std::span<const PaletteGeneratorParameterDescriptor>(RandomSmoothParameterDescriptors)},
    {.id = "lw.random-cycle",
     .displayName = "Random Cycle",
     .parameters = std::span<const PaletteGeneratorParameterDescriptor>(RandomCycleParameterDescriptors)},
}};

static constexpr std::array<PaletteGeneratorParameterBinding, 5> RainbowBindings{{
    {.descriptor = &RainbowParameterDescriptors[0], .internalKey = "stop_count"},
    {.descriptor = &RainbowParameterDescriptors[1],
     .internalKey = "saturation",
     .conversion = PaletteParameterConversion::UnitFloatToColorComponent},
    {.descriptor = &RainbowParameterDescriptors[2],
     .internalKey = "brightness",
     .conversion = PaletteParameterConversion::UnitFloatToColorComponent},
    {.descriptor = &RainbowParameterDescriptors[3], .internalKey = "hue_offset"},
    {.descriptor = &RainbowParameterDescriptors[4], .applyToPalette = false, .applyToUpdateStep = true},
}};

static constexpr std::array<PaletteGeneratorParameterBinding, 6> TemporalRainbowBindings{{
    {.descriptor = &TemporalRainbowParameterDescriptors[0], .internalKey = "stop_count"},
    {.descriptor = &TemporalRainbowParameterDescriptors[1],
     .internalKey = "saturation",
     .conversion = PaletteParameterConversion::UnitFloatToColorComponent},
    {.descriptor = &TemporalRainbowParameterDescriptors[2],
     .internalKey = "brightness",
     .conversion = PaletteParameterConversion::UnitFloatToColorComponent},
    {.descriptor = &TemporalRainbowParameterDescriptors[3], .internalKey = "hue_offset"},
    {.descriptor = &TemporalRainbowParameterDescriptors[4], .internalKey = "step_index"},
    {.descriptor = &TemporalRainbowParameterDescriptors[5], .applyToPalette = false, .applyToUpdateStep = true},
}};

static constexpr std::array<PaletteGeneratorParameterBinding, 3> RandomSmoothBindings{{
    {.descriptor = &RandomSmoothParameterDescriptors[0], .internalKey = "stop_count"},
    {.descriptor = &RandomSmoothParameterDescriptors[1], .internalKey = "seed"},
    {.descriptor = &RandomSmoothParameterDescriptors[2], .internalKey = "progress_step", .applyToUpdateStep = true},
}};

static constexpr std::array<PaletteGeneratorParameterBinding, 3> RandomCycleBindings{{
    {.descriptor = &RandomCycleParameterDescriptors[0], .internalKey = "stop_count"},
    {.descriptor = &RandomCycleParameterDescriptors[1], .internalKey = "seed"},
    {.descriptor = &RandomCycleParameterDescriptors[2], .internalKey = "cycle_step", .applyToUpdateStep = true},
}};

static constexpr std::array<PaletteGeneratorRegistration, 4> GeneratorRegistrations{{
    {.descriptor = &GeneratorDescriptors[0],
     .bindings = std::span<const PaletteGeneratorParameterBinding>(RainbowBindings),
     .createPalette = createRainbowPalette},
    {.descriptor = &GeneratorDescriptors[1],
     .bindings = std::span<const PaletteGeneratorParameterBinding>(TemporalRainbowBindings),
     .createPalette = createTemporalRainbowPalette},
    {.descriptor = &GeneratorDescriptors[2],
     .bindings = std::span<const PaletteGeneratorParameterBinding>(RandomSmoothBindings),
     .createPalette = createRandomSmoothPalette},
    {.descriptor = &GeneratorDescriptors[3],
     .bindings = std::span<const PaletteGeneratorParameterBinding>(RandomCycleBindings),
     .createPalette = createRandomCyclePalette},
}};

[[nodiscard]] const PaletteGeneratorRegistration* findGeneratorRegistration(const std::string_view generatorId)
{
    for (const PaletteGeneratorRegistration& registration : GeneratorRegistrations)
    {
        if (registration.descriptor != nullptr && registration.descriptor->id == generatorId)
        {
            return &registration;
        }
    }

    return nullptr;
}

[[nodiscard]] const std::string* findSourceParameterValue(const PaletteSourceConfig& source,
                                                          const PaletteGeneratorParameterBinding& binding)
{
    if (binding.descriptor == nullptr)
    {
        return nullptr;
    }

    const auto canonicalIterator = source.params.find(std::string(binding.descriptor->key));
    if (canonicalIterator != source.params.end())
    {
        return &canonicalIterator->second;
    }

    if (binding.internalKey == nullptr || binding.descriptor->key == binding.internalKey)
    {
        return nullptr;
    }

    const auto aliasIterator = source.params.find(binding.internalKey);
    if (aliasIterator == source.params.end())
    {
        return nullptr;
    }

    return &aliasIterator->second;
}

[[nodiscard]] const PaletteGeneratorParameterBinding*
findParameterBinding(const PaletteGeneratorRegistration& registration, const std::string_view key)
{
    for (const PaletteGeneratorParameterBinding& binding : registration.bindings)
    {
        if (binding.descriptor == nullptr)
        {
            continue;
        }

        if (binding.descriptor->key == key)
        {
            return &binding;
        }

        if (binding.internalKey != nullptr && binding.descriptor->key != binding.internalKey &&
            binding.internalKey == key)
        {
            return &binding;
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

[[nodiscard]] bool translatePaletteParameterValue(const PaletteGeneratorParameterBinding& binding,
                                                  const std::string& sourceValue, std::string& translatedValue)
{
    if (binding.conversion == PaletteParameterConversion::Passthrough)
    {
        translatedValue = sourceValue;
        return true;
    }

    float unitValue = 0.0f;
    if (!tryParseFloat(sourceValue, unitValue) || unitValue < 0.0f || unitValue > 1.0f)
    {
        return false;
    }

    const uint32_t scaledValue =
        static_cast<uint32_t>(std::lround(unitValue * static_cast<float>(Color::MaxComponent)));
    translatedValue = std::to_string(std::min<uint32_t>(scaledValue, static_cast<uint32_t>(Color::MaxComponent)));
    return true;
}

[[nodiscard]] bool applyPaletteSettings(const PaletteGeneratorRegistration& registration,
                                        const PaletteSourceConfig& source, RuntimePaletteInterface& palette)
{
    std::size_t appliedCount = 0;
    for (const PaletteGeneratorParameterBinding& binding : registration.bindings)
    {
        if (binding.applyToPalette && findSourceParameterValue(source, binding) != nullptr)
        {
            ++appliedCount;
        }
    }

    if (appliedCount == 0)
    {
        return true;
    }

    std::vector<std::string> translatedValues;
    translatedValues.reserve(appliedCount);

    std::vector<RuntimePaletteInterface::SettingsEntry> settings;
    settings.reserve(appliedCount);

    for (const PaletteGeneratorParameterBinding& binding : registration.bindings)
    {
        if (!binding.applyToPalette || binding.internalKey == nullptr)
        {
            continue;
        }

        const std::string* sourceValue = findSourceParameterValue(source, binding);
        if (sourceValue == nullptr)
        {
            continue;
        }

        translatedValues.emplace_back();
        if (!translatePaletteParameterValue(binding, *sourceValue, translatedValues.back()))
        {
            return false;
        }

        settings.emplace_back(binding.internalKey, translatedValues.back().c_str());
    }

    palette.updateSettings(std::span<const RuntimePaletteInterface::SettingsEntry>(settings.data(), settings.size()));
    return true;
}

[[nodiscard]] uint8_t resolveDefaultUpdateStep(const PaletteGeneratorRegistration& registration,
                                               const PaletteSourceConfig& source)
{
    for (const PaletteGeneratorParameterBinding& binding : registration.bindings)
    {
        if (!binding.applyToUpdateStep || binding.descriptor == nullptr)
        {
            continue;
        }

        const std::string* sourceValue = findSourceParameterValue(source, binding);
        const std::string rawValue =
            sourceValue != nullptr ? *sourceValue : std::string(binding.descriptor->defaultValue);

        uint32_t parsedValue = 1;
        if (!tryParseUint32(rawValue, parsedValue))
        {
            return 1u;
        }

        return std::max<uint8_t>(static_cast<uint8_t>(std::min<uint32_t>(parsedValue, 255u)), 1u);
    }

    return 1u;
}

} // namespace

std::span<const PaletteGeneratorDescriptor> paletteGeneratorDescriptors()
{
    return std::span<const PaletteGeneratorDescriptor>(GeneratorDescriptors);
}

const PaletteGeneratorDescriptor* findPaletteGeneratorDescriptor(const std::string_view generatorId)
{
    const PaletteGeneratorRegistration* registration = findGeneratorRegistration(generatorId);
    return registration != nullptr ? registration->descriptor : nullptr;
}

bool validatePaletteGeneratorSource(const PaletteSourceConfig& source)
{
    const PaletteGeneratorRegistration* registration = findGeneratorRegistration(source.generatorId);
    if (registration == nullptr)
    {
        return false;
    }

    for (const PaletteGeneratorParameterBinding& binding : registration->bindings)
    {
        if (binding.descriptor != nullptr && binding.descriptor->required &&
            findSourceParameterValue(source, binding) == nullptr)
        {
            return false;
        }
    }

    for (const auto& [key, value] : source.params)
    {
        const PaletteGeneratorParameterBinding* binding = findParameterBinding(*registration, key);
        if (binding == nullptr)
        {
            continue;
        }

        if (binding->descriptor == nullptr || !validateGeneratorParameterValue(*binding->descriptor, value))
        {
            return false;
        }
    }

    return true;
}

RuntimePaletteHandle buildPaletteGeneratorRuntime(const PaletteSourceConfig& source)
{
    if (source.generatorId.empty())
    {
        return nullptr;
    }

    const PaletteGeneratorRegistration* registration = findGeneratorRegistration(source.generatorId);
    if (registration == nullptr || registration->createPalette == nullptr)
    {
        return nullptr;
    }

    RuntimePaletteHandle generator = registration->createPalette();
    if (!generator || !applyPaletteSettings(*registration, source, *generator))
    {
        return nullptr;
    }

    return std::make_unique<SteppedPalette>(std::move(generator), resolveDefaultUpdateStep(*registration, source));
}

} // namespace PicoLED