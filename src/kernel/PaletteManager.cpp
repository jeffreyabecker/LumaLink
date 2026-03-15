#include "kernel/PaletteManager.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

#include "render/PaletteFactory.h"
#include "render/PaletteGeneratorRegistry.h"

namespace PicoLED
{

namespace
{

[[nodiscard]] std::vector<std::string> buildSupportedGeneratorIds()
{
    std::vector<std::string> ids;
    const std::span<const PaletteGeneratorDescriptor> generators = paletteGeneratorDescriptors();
    ids.reserve(generators.size());

    for (const PaletteGeneratorDescriptor& generator : generators)
    {
        ids.push_back(std::string(generator.id));
    }

    return ids;
}

static const std::vector<std::string> SupportedGeneratorIds = buildSupportedGeneratorIds();

struct RuntimeBuildResult
{
    std::vector<PaletteDefinitionConfig> resolvedDefinitions;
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
           left.params == right.params && left.hasStopsField == right.hasStopsField &&
           left.hasGeneratorField == right.hasGeneratorField && left.hasParamsField == right.hasParamsField &&
           left.hasParamsObject == right.hasParamsObject;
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

[[nodiscard]] bool buildRuntimeState(const std::vector<PaletteDefinitionConfig>& sourcePalettes,
                                     const bool allowPartial, RuntimeBuildResult& result)
{
    result.resolvedDefinitions.clear();

    for (const PaletteDefinitionConfig& definition : sourcePalettes)
    {
        if (!buildRuntimePaletteFromDefinition(definition))
        {
            if (!allowPartial)
            {
                return false;
            }

            continue;
        }

        result.resolvedDefinitions.push_back(definition);
    }

    return !result.resolvedDefinitions.empty();
}

} // namespace

PaletteManager::PaletteManager(ConfigurationManager& configurationManager) : configurationManager_(configurationManager)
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
    return std::span<const std::string>(SupportedGeneratorIds.data(), SupportedGeneratorIds.size());
}

std::span<const PaletteDefinitionConfig> PaletteManager::palettes() const
{
    return std::span<const PaletteDefinitionConfig>(activeCatalog_.palettes.data(), activeCatalog_.palettes.size());
}

uint64_t PaletteManager::catalogVersion() const
{
    return catalogVersion_;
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

    paletteIndexById_.clear();
    paletteIndexById_.reserve(activeCatalog_.palettes.size());
    for (std::size_t index = 0; index < activeCatalog_.palettes.size(); ++index)
    {
        paletteIndexById_[activeCatalog_.palettes[index].id] = index;
    }

    ++catalogVersion_;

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

    ++catalogVersion_;

    if (catalogChanged != nullptr)
    {
        *catalogChanged = changed;
    }

    return true;
}

} // namespace PicoLED