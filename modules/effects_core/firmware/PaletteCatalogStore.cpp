#include "modules/effects_core/firmware/PaletteCatalogStore.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "ConfigurationManager.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"

namespace lumalink
{

namespace
{
std::string defaultFallbackPaletteStops()
{
    return makeFullRangeStopPaletteSource("000000", "FFFFFF");
}

static constexpr std::string_view PaletteManagementRoot = "palettes";
static constexpr std::string_view HomepageCurationKey = "homepage";

std::string paletteDocumentKey(std::string_view paletteId)
{
    std::string key(PaletteManagementRoot);
    key += '/';
    key.append(paletteId.begin(), paletteId.end());
    return key;
}

std::string homepageCurationDocumentKey()
{
    return paletteDocumentKey(HomepageCurationKey);
}

TypedConfigManager<HomepagePaletteCurationDocument, HomepagePaletteCurationDocumentSpec>
homepageCurationManager(ConfigurationManager& configurationManager)
{
    return TypedConfigManager<HomepagePaletteCurationDocument, HomepagePaletteCurationDocumentSpec>(
        configurationManager);
}

TypedConfigManager<PaletteCatalogEntry, StoppedPaletteCatalogEntrySpec>
paletteEntryManager(ConfigurationManager& configurationManager)
{
    return TypedConfigManager<PaletteCatalogEntry, StoppedPaletteCatalogEntrySpec>(configurationManager);
}

RuntimePaletteHandle buildDefaultPalette()
{
    const std::string stops = defaultFallbackPaletteStops();
    return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(stops.c_str());
}

bool paletteLess(const PaletteCatalogEntry& left, const PaletteCatalogEntry& right)
{
    if (left.displayName != right.displayName)
    {
        return left.displayName < right.displayName;
    }

    return left.id < right.id;
}

void sortPalettes(std::vector<PaletteCatalogEntry>& palettes)
{
    std::sort(palettes.begin(), palettes.end(), paletteLess);
}

} // namespace

PaletteCatalogStore::PaletteCatalogStore() = default;

PaletteCatalogStore::PaletteCatalogStore(ConfigurationManager& configManager) : configManager_(&configManager)
{
}

PaletteCatalogStore::~PaletteCatalogStore() = default;

std::vector<PaletteCatalogEntry> PaletteCatalogStore::palettes() const
{
    ensureStoppedPalettesLoaded();

    std::vector<PaletteCatalogEntry> entries;
    entries.reserve(registeredPaletteEntries_.size());
    for (const PaletteRecord& record : registeredPaletteEntries_)
    {
        entries.push_back(record.entry);
    }

    sortPalettes(entries);
    return entries;
}

std::optional<PaletteCatalogEntry> PaletteCatalogStore::findPalette(const std::string_view paletteId) const
{
    ensureStoppedPalettesLoaded();

    for (const PaletteRecord& registeredPalette : registeredPaletteEntries_)
    {
        if (registeredPalette.entry.id == paletteId)
        {
            return registeredPalette.entry;
        }
    }

    return std::nullopt;
}

std::vector<std::string> PaletteCatalogStore::homepagePaletteIds() const
{
    return loadHomepageCuration();
}

RuntimePaletteHandle PaletteCatalogStore::createPalette(const std::string_view source) const
{
    if (source.empty())
    {
        return buildDefaultPalette();
    }

    const std::string stopSource(source);
    RuntimePaletteHandle parsedPalette = ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(stopSource.c_str());
    if (parsedPalette != nullptr)
    {
        return parsedPalette;
    }

    ensureStoppedPalettesLoaded();

    auto ptr = std::find_if(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
                            [source](const PaletteRecord& record)
                            { return record.entry.id == source && record.factory != nullptr; });
    if (ptr != registeredPaletteEntries_.end())
    {
        RuntimePaletteHandle registeredPaletteInstance = ptr->factory();
        if (registeredPaletteInstance != nullptr)
        {
            return registeredPaletteInstance;
        }
    }

    return buildDefaultPalette();
}

bool PaletteCatalogStore::registerPalette(std::string id, std::string displayName, JsonDocument parameterSchema,
                                          RuntimePaletteFactory factory,
                                          render::ParameterValidationCallback validateParameters)
{
    if (id.empty() || displayName.empty() || !isValidIdPattern(id) || !factory ||
        !static_cast<bool>(validateParameters))
    {
        return false;
    }

    RuntimePaletteHandle paletteInstance = factory();
    if (paletteInstance == nullptr)
    {
        return false;
    }

    if (paletteIdExists(id))
    {
        return false;
    }

    PaletteRecord palette;
    palette.entry.kind = PaletteKind::Generator;
    palette.entry.id = std::move(id);
    palette.entry.displayName = std::move(displayName);
    if (parameterSchema.as<JsonVariantConst>().is<JsonObjectConst>())
    {
        palette.entry.parameters = std::move(parameterSchema);
    }
    else
    {
        palette.entry.parameters = render::makeEmptyEffectParameterSchema();
    }
    palette.validateParameters = std::move(validateParameters);
    palette.factory = std::move(factory);

    registeredPaletteEntries_.push_back(std::move(palette));
    std::sort(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
              [](const PaletteRecord& left, const PaletteRecord& right)
              { return paletteLess(left.entry, right.entry); });
    return true;
}

bool PaletteCatalogStore::upsertPalette(std::string id, std::string displayName, std::string stops)
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    ensureStoppedPalettesLoaded();

    PaletteCatalogEntry record;
    record.kind = PaletteKind::Stopped;
    record.id = std::move(id);
    record.displayName = std::move(displayName);
    record.stops = std::move(stops);
    record.parameters = render::makeEmptyEffectParameterSchema();

    auto existing = std::find_if(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
                                 [&record](const PaletteRecord& entry) { return entry.entry.id == record.id; });
    if (existing != registeredPaletteEntries_.end() && existing->entry.kind != PaletteKind::Stopped)
    {
        return false;
    }

    if (existing != registeredPaletteEntries_.end() && existing->entry == record)
    {
        return true;
    }

    if (!writeStoppedPaletteEntry(record))
    {
        return false;
    }

    PaletteRecord stoppedRecord;
    stoppedRecord.entry = record;
    stoppedRecord.entry.parameters = render::makeEmptyEffectParameterSchema();
    stoppedRecord.validateParameters = render::makeObjectParameterValidator();
    const std::string stopSource = *stoppedRecord.entry.stops;
    stoppedRecord.factory = [stopSource]() -> RuntimePaletteHandle
    { return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(stopSource.c_str()); };

    if (existing != registeredPaletteEntries_.end())
    {
        *existing = std::move(stoppedRecord);
    }
    else
    {
        registeredPaletteEntries_.push_back(std::move(stoppedRecord));
    }

    std::sort(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
              [](const PaletteRecord& left, const PaletteRecord& right)
              { return paletteLess(left.entry, right.entry); });

    return true;
}

bool PaletteCatalogStore::removePalette(const std::string_view paletteId)
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    ensureStoppedPalettesLoaded();

    auto existing = std::find_if(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
                                 [paletteId](const PaletteRecord& entry) { return entry.entry.id == paletteId; });
    if (existing == registeredPaletteEntries_.end() || existing->entry.kind != PaletteKind::Stopped)
    {
        return true;
    }

    const std::vector<std::string> currentHomepageIds = loadHomepageCuration();
    std::vector<std::string> updatedHomepageIds = currentHomepageIds;
    updatedHomepageIds.erase(std::remove(updatedHomepageIds.begin(), updatedHomepageIds.end(), std::string(paletteId)),
                             updatedHomepageIds.end());
    if (updatedHomepageIds != currentHomepageIds && !writeHomepageCurationDocument(updatedHomepageIds))
    {
        return false;
    }

    if (!paletteEntryManager(*configManager_).remove(paletteDocumentKey(paletteId)))
    {
        return false;
    }

    registeredPaletteEntries_.erase(existing);
    return true;
}

bool PaletteCatalogStore::setHomepagePaletteIds(std::vector<std::string> paletteIds)
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    normalizeHomepagePaletteIds(paletteIds);
    if (loadHomepageCuration() == paletteIds)
    {
        return true;
    }

    if (!writeHomepageCurationDocument(paletteIds))
    {
        return false;
    }
    return true;
}

void PaletteCatalogStore::ensureStoppedPalettesLoaded() const
{
    if (stoppedPalettesLoaded_)
    {
        return;
    }

    stoppedPalettesLoaded_ = true;
    if (configManager_ == nullptr)
    {
        return;
    }

    const std::vector<std::string> keys = paletteEntryManager(*configManager_).listDocuments(PaletteManagementRoot);
    registeredPaletteEntries_.reserve(registeredPaletteEntries_.size() + keys.size());
    for (const std::string& key : keys)
    {
        const std::optional<PaletteCatalogEntry> record =
            paletteEntryManager(*configManager_).read(paletteDocumentKey(key));
        if (!record.has_value() || record->id != key)
        {
            continue;
        }

        const bool duplicateId =
            std::any_of(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
                        [&record](const PaletteRecord& entry) { return entry.entry.id == record->id; });
        if (!duplicateId)
        {
            PaletteRecord stoppedRecord;
            stoppedRecord.entry = *record;
            stoppedRecord.entry.parameters = render::makeEmptyEffectParameterSchema();
            stoppedRecord.validateParameters = render::makeObjectParameterValidator();
            if (stoppedRecord.entry.stops.has_value())
            {
                const std::string stopSource = *stoppedRecord.entry.stops;
                stoppedRecord.factory = [stopSource]() -> RuntimePaletteHandle
                { return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(stopSource.c_str()); };
            }
            registeredPaletteEntries_.push_back(std::move(stoppedRecord));
        }
    }

    std::sort(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
              [](const PaletteRecord& left, const PaletteRecord& right)
              { return paletteLess(left.entry, right.entry); });
}

std::vector<std::string> PaletteCatalogStore::loadHomepageCuration() const
{
    std::vector<std::string> paletteIds;
    if (configManager_ == nullptr)
    {
        return paletteIds;
    }

    const std::optional<HomepagePaletteCurationDocument> curationDocument =
        homepageCurationManager(*configManager_).read(homepageCurationDocumentKey());
    if (!curationDocument.has_value())
    {
        return paletteIds;
    }

    paletteIds = curationDocument->paletteIds;
    normalizeHomepagePaletteIds(paletteIds);
    return paletteIds;
}

bool PaletteCatalogStore::writeStoppedPaletteEntry(const PaletteCatalogEntry& record) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    return paletteEntryManager(*configManager_).write(paletteDocumentKey(record.id), record);
}

bool PaletteCatalogStore::writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    const HomepagePaletteCurationDocument document{1, "palette-homepage-curation", paletteIds};

    return homepageCurationManager(*configManager_).write(homepageCurationDocumentKey(), document);
}

void PaletteCatalogStore::normalizeHomepagePaletteIds(std::vector<std::string>& paletteIds) const
{
    std::unordered_set<std::string> seen;
    auto iterator = paletteIds.begin();
    while (iterator != paletteIds.end())
    {
        if (!paletteIdExists(*iterator) || !seen.insert(*iterator).second)
        {
            iterator = paletteIds.erase(iterator);
            continue;
        }

        ++iterator;
    }
}

bool PaletteCatalogStore::paletteIdExists(const std::string_view paletteId) const
{
    ensureStoppedPalettesLoaded();

    for (const PaletteRecord& registeredPalette : registeredPaletteEntries_)
    {
        if (registeredPalette.entry.id == paletteId)
        {
            return true;
        }
    }

    return false;
}

} // namespace lumalink