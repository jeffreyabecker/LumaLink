#include "kernel/PaletteManager.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <unordered_map>
#include <unordered_set>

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

[[nodiscard]] bool paletteLess(const PaletteDefinitionConfig& left, const PaletteDefinitionConfig& right)
{
    if (left.sortOrder != right.sortOrder)
    {
        return left.sortOrder < right.sortOrder;
    }

    if (left.displayName != right.displayName)
    {
        return left.displayName < right.displayName;
    }

    return left.id < right.id;
}

void sortCatalog(PaletteCatalogConfig& catalog)
{
    std::sort(catalog.palettes.begin(), catalog.palettes.end(), paletteLess);
}

void sortCatalog(DefaultPaletteCatalogConfig& catalog)
{
    std::sort(catalog.palettes.begin(), catalog.palettes.end(), paletteLess);
}

template <typename TCatalog> [[nodiscard]] TCatalog filterValidCatalog(const TCatalog& source)
{
    TCatalog filtered;
    filtered.version = source.version;

    const std::vector<PaletteConfigIssue> issues = source.validate();
    std::vector<bool> skip(source.palettes.size(), false);
    for (const PaletteConfigIssue& issue : issues)
    {
        if (issue.paletteIndex < skip.size())
        {
            skip[issue.paletteIndex] = true;
        }
    }

    for (std::size_t index = 0; index < source.palettes.size(); ++index)
    {
        if (!skip[index])
        {
            filtered.palettes.push_back(source.palettes[index]);
        }
    }

    sortCatalog(filtered);
    return filtered;
}

[[nodiscard]] bool sourcesEqual(const PaletteSourceConfig& left, const PaletteSourceConfig& right)
{
    return left.kind == right.kind && left.stops == right.stops && left.generatorId == right.generatorId &&
           left.paramsJson == right.paramsJson && left.hasStopsField == right.hasStopsField &&
           left.hasGeneratorField == right.hasGeneratorField && left.hasParamsField == right.hasParamsField;
}

[[nodiscard]] bool definitionsEqual(const PaletteDefinitionConfig& left, const PaletteDefinitionConfig& right)
{
    return left.id == right.id && left.displayName == right.displayName && left.sortOrder == right.sortOrder &&
           sourcesEqual(left.source, right.source);
}

template <typename TCatalog> [[nodiscard]] bool catalogsEqual(const TCatalog& left, const TCatalog& right)
{
    if (left.version != right.version || left.palettes.size() != right.palettes.size())
    {
        return false;
    }

    for (std::size_t index = 0; index < left.palettes.size(); ++index)
    {
        if (!definitionsEqual(left.palettes[index], right.palettes[index]))
        {
            return false;
        }
    }

    return true;
}

[[nodiscard]] bool hasExactIds(const std::vector<PaletteDefinitionConfig>& palettes,
                               const std::vector<std::string>& ids)
{
    if (palettes.size() != ids.size())
    {
        return false;
    }

    std::unordered_set<std::string> expectedIds;
    expectedIds.reserve(palettes.size());
    for (const PaletteDefinitionConfig& palette : palettes)
    {
        expectedIds.insert(palette.id);
    }

    std::unordered_set<std::string> suppliedIds;
    suppliedIds.reserve(ids.size());
    for (const std::string& id : ids)
    {
        if (!expectedIds.contains(id) || !suppliedIds.insert(id).second)
        {
            return false;
        }
    }

    return true;
}

template <typename TPalette> [[nodiscard]] std::size_t findFallbackIndex(const std::vector<TPalette>& palettes)
{
    for (std::size_t index = 0; index < palettes.size(); ++index)
    {
        if (palettes[index].id == FallbackPaletteId)
        {
            return index;
        }
    }

    return 0;
}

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
        resolved.stops = std::vector<GradientStop>{};
        resolved.stops.reserve(palette.stops().size());
        for (const auto& stop : palette.stops())
        {
            resolved.stops.push_back(GradientStop{
                .position = static_cast<uint8_t>(stop.index),
                .color = stop.color,
            });
        }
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
    resolved.stops.reserve(generator->stops().size());
    for (std::size_t index = 0; index < generator->stops().size(); ++index)
    {
        const uint8_t position = (generator->stops().size() > 1)
                                     ? static_cast<uint8_t>((index * 255u) / (generator->stops().size() - 1u))
                                     : 0;
        resolved.stops.push_back(GradientStop{
            .position = position,
            .color = generator->stops()[index].color,
        });
    }

    if (generatorBinding != nullptr)
    {
        generatorBinding->palette = std::move(generator);
        generatorBinding->updateStep = updateStep;
    }

    return true;
}

[[nodiscard]] std::span<const std::string> supportedGeneratorIdsView()
{
    return std::span<const std::string>(SupportedGeneratorIds.data(), SupportedGeneratorIds.size());
}

[[nodiscard]] std::vector<GradientStop> copyStops(const RuntimePaletteInterface::StopsView stops,
                                                  const bool normalizeGeneratorStops)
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

[[nodiscard]] RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteDefinitionConfig& definition)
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

[[nodiscard]] bool buildRuntimeState(const std::vector<PaletteDefinitionConfig>& sourcePalettes,
                                     const bool allowPartial, RuntimeBuildResult& result)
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

} // namespace

struct PaletteManager::RuntimeState
{
    std::vector<ResolvedPalette> resolvedPalettes{};
    std::unordered_map<std::string, std::size_t> resolvedPaletteIndexById{};
    std::unordered_map<std::string, RuntimeBuildResult::GeneratorBinding> generatorsByPaletteId{};
    std::size_t fallbackResolvedPaletteIndex = 0;
    uint64_t paletteDefinitionVersion = 0;
    uint64_t resolvedPaletteVersion = 0;
};

PaletteManager::PaletteManager(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager), runtimeState_(std::make_unique<RuntimeState>())
{
}

PaletteManager::~PaletteManager() = default;

bool PaletteManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!configurationManager_.ready())
    {
        return false;
    }

    const JsonObject defaultsJson = configurationManager_.read("default-palettes");
    if (defaultsJson.isNull() || defaultsJson.size() == 0)
    {
        return false;
    }

    defaultCatalog_ = filterValidCatalog(DefaultPaletteCatalogConfig::fromJsonObject(defaultsJson));
    if (defaultCatalog_.palettes.empty())
    {
        return false;
    }

    const JsonObject activeJson = configurationManager_.read("palettes");
    bool shouldPersistActiveCatalog = false;

    if (activeJson.isNull() || activeJson.size() == 0)
    {
        activeCatalog_.version = defaultCatalog_.version;
        activeCatalog_.palettes = defaultCatalog_.palettes;
        shouldPersistActiveCatalog = true;
    }
    else
    {
        const PaletteCatalogConfig parsedActive = PaletteCatalogConfig::fromJsonObject(activeJson);
        const PaletteCatalogConfig filteredActive = filterValidCatalog(parsedActive);

        if (filteredActive.palettes.empty())
        {
            activeCatalog_.version = defaultCatalog_.version;
            activeCatalog_.palettes = defaultCatalog_.palettes;
            shouldPersistActiveCatalog = true;
        }
        else
        {
            activeCatalog_ = filteredActive;
            shouldPersistActiveCatalog = !catalogsEqual(parsedActive, filteredActive);
        }
    }

    bool catalogChanged = false;
    if (!rebuildState(true, &catalogChanged))
    {
        return false;
    }

    shouldPersistActiveCatalog = shouldPersistActiveCatalog || catalogChanged;

    if (shouldPersistActiveCatalog && !persistActiveCatalog())
    {
        return false;
    }

    initialized_ = true;
    return true;
}

bool PaletteManager::ready() const
{
    return initialized_;
}

std::span<const std::string> PaletteManager::supportedGeneratorIds() const
{
    return supportedGeneratorIdsView();
}

std::span<const PaletteDefinitionConfig> PaletteManager::palettes() const
{
    return std::span<const PaletteDefinitionConfig>(activeCatalog_.palettes.data(), activeCatalog_.palettes.size());
}

uint64_t PaletteManager::paletteDefinitionVersion() const
{
    return runtimeState_->paletteDefinitionVersion;
}

uint64_t PaletteManager::resolvedPaletteVersion() const
{
    return runtimeState_->resolvedPaletteVersion;
}

RuntimePaletteHandle PaletteManager::resolvePalette(std::string_view paletteId) const
{
    const auto iterator = paletteIndexById_.find(std::string(paletteId));
    const std::size_t resolvedIndex = (iterator == paletteIndexById_.end()) ? fallbackPaletteIndex_ : iterator->second;
    return buildRuntimePaletteFromDefinition(activeCatalog_.palettes[resolvedIndex]);
}

const ResolvedPalette& PaletteManager::resolveResolvedPalette(std::string_view paletteId) const
{
    const auto iterator = runtimeState_->resolvedPaletteIndexById.find(std::string(paletteId));
    if (iterator != runtimeState_->resolvedPaletteIndexById.end())
    {
        return runtimeState_->resolvedPalettes[iterator->second];
    }

    return runtimeState_->resolvedPalettes[runtimeState_->fallbackResolvedPaletteIndex];
}

bool PaletteManager::refreshGeneratedPalettes(uint8_t stepOverride)
{
    if (!initialized_)
    {
        return false;
    }

    bool updatedAny = false;

    for (auto& [paletteId, binding] : runtimeState_->generatorsByPaletteId)
    {
        const uint8_t step = (stepOverride == 0) ? binding.updateStep : stepOverride;
        binding.palette->update(step);

        const auto resolvedIterator = runtimeState_->resolvedPaletteIndexById.find(paletteId);
        if (resolvedIterator == runtimeState_->resolvedPaletteIndexById.end())
        {
            continue;
        }

        runtimeState_->resolvedPalettes[resolvedIterator->second].stops = copyStops(binding.palette->stops(), true);
        updatedAny = true;
    }

    if (updatedAny)
    {
        ++runtimeState_->resolvedPaletteVersion;
    }

    return true;
}

bool PaletteManager::replaceActiveCatalog(const PaletteCatalogConfig& catalog)
{
    PaletteCatalogConfig filteredCatalog = filterValidCatalog(catalog);
    if (filteredCatalog.palettes.empty() || filteredCatalog.palettes.size() != catalog.palettes.size())
    {
        return false;
    }

    sortCatalog(filteredCatalog);

    RuntimeBuildResult buildResult;
    if (!buildRuntimeState(filteredCatalog.palettes, false, buildResult))
    {
        return false;
    }

    activeCatalog_ = std::move(filteredCatalog);
    activeCatalog_.palettes = std::move(buildResult.resolvedDefinitions);
    runtimeState_->resolvedPalettes = std::move(buildResult.resolvedPalettes);
    runtimeState_->resolvedPaletteIndexById = std::move(buildResult.resolvedPaletteIndexById);
    runtimeState_->generatorsByPaletteId = std::move(buildResult.generatorsByPaletteId);

    paletteIndexById_.clear();
    paletteIndexById_.reserve(activeCatalog_.palettes.size());
    for (std::size_t index = 0; index < activeCatalog_.palettes.size(); ++index)
    {
        paletteIndexById_[activeCatalog_.palettes[index].id] = index;
    }

    fallbackPaletteIndex_ = findFallbackIndex(activeCatalog_.palettes);
    runtimeState_->fallbackResolvedPaletteIndex = findFallbackIndex(runtimeState_->resolvedPalettes);
    ++runtimeState_->paletteDefinitionVersion;
    ++runtimeState_->resolvedPaletteVersion;

    return persistActiveCatalog();
}

bool PaletteManager::upsertPalette(const PaletteDefinitionConfig& palette)
{
    PaletteCatalogConfig updatedCatalog = activeCatalog_;

    bool replaced = false;
    for (PaletteDefinitionConfig& existing : updatedCatalog.palettes)
    {
        if (existing.id == palette.id)
        {
            existing = palette;
            replaced = true;
            break;
        }
    }

    if (!replaced)
    {
        updatedCatalog.palettes.push_back(palette);
    }

    return replaceActiveCatalog(updatedCatalog);
}

bool PaletteManager::removePalette(std::string_view paletteId)
{
    PaletteCatalogConfig updatedCatalog = activeCatalog_;
    const auto newEnd =
        std::remove_if(updatedCatalog.palettes.begin(), updatedCatalog.palettes.end(),
                       [paletteId](const PaletteDefinitionConfig& palette) { return palette.id == paletteId; });

    if (newEnd == updatedCatalog.palettes.end())
    {
        return false;
    }

    updatedCatalog.palettes.erase(newEnd, updatedCatalog.palettes.end());
    if (updatedCatalog.palettes.empty())
    {
        return false;
    }

    return replaceActiveCatalog(updatedCatalog);
}

bool PaletteManager::reorderPalettes(const std::vector<std::string>& orderedIds)
{
    if (!hasExactIds(activeCatalog_.palettes, orderedIds))
    {
        return false;
    }

    PaletteCatalogConfig updatedCatalog = activeCatalog_;
    std::unordered_map<std::string, double> sortOrders;
    sortOrders.reserve(orderedIds.size());

    double nextSortOrder = 10.0;
    for (const std::string& id : orderedIds)
    {
        sortOrders.emplace(id, nextSortOrder);
        nextSortOrder += 10.0;
    }

    for (PaletteDefinitionConfig& palette : updatedCatalog.palettes)
    {
        palette.sortOrder = sortOrders.at(palette.id);
    }

    return replaceActiveCatalog(updatedCatalog);
}

bool PaletteManager::persistActiveCatalog()
{
    return configurationManager_.write("palettes", activeCatalog_);
}

bool PaletteManager::rebuildState(const bool allowPartial, bool* catalogChanged)
{
    sortCatalog(activeCatalog_);

    RuntimeBuildResult buildResult;
    if (!buildRuntimeState(activeCatalog_.palettes, allowPartial, buildResult))
    {
        return false;
    }

    const bool changed = buildResult.resolvedDefinitions.size() != activeCatalog_.palettes.size();
    activeCatalog_.palettes = std::move(buildResult.resolvedDefinitions);

    paletteIndexById_.clear();
    paletteIndexById_.reserve(activeCatalog_.palettes.size());

    for (std::size_t index = 0; index < activeCatalog_.palettes.size(); ++index)
    {
        paletteIndexById_[activeCatalog_.palettes[index].id] = index;
    }

    fallbackPaletteIndex_ = findFallbackIndex(activeCatalog_.palettes);

    runtimeState_->resolvedPalettes = std::move(buildResult.resolvedPalettes);
    runtimeState_->resolvedPaletteIndexById = std::move(buildResult.resolvedPaletteIndexById);
    runtimeState_->generatorsByPaletteId = std::move(buildResult.generatorsByPaletteId);
    runtimeState_->fallbackResolvedPaletteIndex = findFallbackIndex(runtimeState_->resolvedPalettes);
    ++runtimeState_->paletteDefinitionVersion;
    ++runtimeState_->resolvedPaletteVersion;

    if (catalogChanged != nullptr)
    {
        *catalogChanged = changed;
    }

    return true;
}

} // namespace PicoLED