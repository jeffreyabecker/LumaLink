#include "modules/effects_core/firmware/PaletteCatalogStore.h"

#include <algorithm>
#include <charconv>
#include <cctype>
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

std::string_view trimAsciiWhitespace(const std::string_view value)
{
    size_t start = 0;
    size_t end = value.size();

    while (start < end && std::isspace(static_cast<unsigned char>(value[start])) != 0)
    {
        ++start;
    }

    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0)
    {
        --end;
    }

    return value.substr(start, end - start);
}

std::string normalizeExplicitStopDomain(const std::string_view stops)
{
    struct ParsedStop
    {
        size_t index = 0;
        std::string_view colorToken{};
    };

    std::vector<ParsedStop> parsedStops;
    size_t cursor = 0;
    while (cursor < stops.size())
    {
        const size_t nextSeparator = stops.find('|', cursor);
        const std::string_view token = trimAsciiWhitespace(stops.substr(
            cursor, nextSeparator == std::string_view::npos ? std::string_view::npos : nextSeparator - cursor));
        const size_t commaIndex = token.find(',');
        if (commaIndex == std::string_view::npos)
        {
            return std::string(stops);
        }

        const std::string_view indexToken = trimAsciiWhitespace(token.substr(0, commaIndex));
        const std::string_view colorToken = trimAsciiWhitespace(token.substr(commaIndex + 1));
        if (indexToken.empty() || colorToken.empty())
        {
            return std::string(stops);
        }

        size_t parsedIndex = 0;
        const auto [parseEnd, parseError] =
            std::from_chars(indexToken.data(), indexToken.data() + indexToken.size(), parsedIndex);
        if (parseError != std::errc{} || parseEnd != indexToken.data() + indexToken.size())
        {
            return std::string(stops);
        }

        parsedStops.push_back(ParsedStop{.index = parsedIndex, .colorToken = colorToken});
        if (nextSeparator == std::string_view::npos)
        {
            break;
        }

        cursor = nextSeparator + 1;
    }

    if (parsedStops.size() < 2)
    {
        return std::string(stops);
    }

    const size_t sourceMaxIndex = parsedStops.back().index;
    if (sourceMaxIndex == 0 || sourceMaxIndex == PaletteDomainMaxIndex)
    {
        return std::string(stops);
    }

    std::string normalized;
    for (size_t index = 0; index < parsedStops.size(); ++index)
    {
        if (!normalized.empty())
        {
            normalized += '|';
        }

        const size_t scaledIndex = static_cast<size_t>(
            (static_cast<uint64_t>(parsedStops[index].index) * PaletteDomainMaxIndex) / sourceMaxIndex);
        normalized += std::to_string(static_cast<unsigned long long>(scaledIndex));
        normalized += ',';
        normalized.append(parsedStops[index].colorToken.begin(), parsedStops[index].colorToken.end());
    }

    return normalized;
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

RuntimePaletteHandle buildStopPalette(const std::string_view stops)
{
    const std::string normalizedStops = normalizeExplicitStopDomain(stops);
    return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(normalizedStops.c_str());
}

RuntimePaletteHandle buildDefaultPalette()
{
    return buildStopPalette(defaultFallbackPaletteStops());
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
    std::vector<PaletteCatalogEntry> entries;
    entries.reserve(registeredPaletteEntries_.size());
    for (const PaletteRecord& record : registeredPaletteEntries_)
    {
        entries.push_back(record.entry);
    }

    std::vector<PaletteCatalogEntry> stoppedEntries = loadStoppedPalettes();
    entries.insert(entries.end(), std::make_move_iterator(stoppedEntries.begin()),
                   std::make_move_iterator(stoppedEntries.end()));

    sortPalettes(entries);
    return entries;
}

std::optional<PaletteCatalogEntry> PaletteCatalogStore::findPalette(const std::string_view paletteId) const
{
    if (const PaletteRecord* registeredPalette = findRegisteredPalette(paletteId); registeredPalette != nullptr)
    {
        return registeredPalette->entry;
    }

    return loadStoppedPalette(paletteId);
}

std::vector<std::string> PaletteCatalogStore::homepagePaletteIds() const
{
    return loadHomepageCuration();
}

RuntimePaletteHandle PaletteCatalogStore::createRegisteredPalette(const std::string_view paletteId) const
{
    const PaletteRecord* registeredPalette = findRegisteredPalette(paletteId);
    if (registeredPalette == nullptr || !registeredPalette->factory)
    {
        return nullptr;
    }

    return registeredPalette->factory();
}

RuntimePaletteHandle PaletteCatalogStore::createPalette(const std::string_view source) const
{
    if (source.empty())
    {
        return buildDefaultPalette();
    }

    if (paletteSourceLooksLikeStops(source))
    {
        RuntimePaletteHandle palette = buildStopPalette(source);
        return palette != nullptr ? std::move(palette) : buildDefaultPalette();
    }

    RuntimePaletteHandle palette = createRegisteredPalette(source);
    if (palette != nullptr)
    {
        return palette;
    }

    if (std::optional<PaletteCatalogEntry> record = findPalette(source);
        record.has_value() && record->kind == PaletteKind::Stopped && record->stops.has_value())
    {
        RuntimePaletteHandle stoppedPalette = buildStopPalette(*record->stops);
        return stoppedPalette != nullptr ? std::move(stoppedPalette) : buildDefaultPalette();
    }

    return buildDefaultPalette();
}

bool PaletteCatalogStore::registerPalette(std::string id, std::string displayName,
                                          JsonDocument parameterSchema,
                                          RuntimePaletteFactory factory,
                                          render::ParameterValidationCallback validateParameters)
{
    return registerPaletteInternal(std::move(id), std::move(displayName), std::move(parameterSchema),
                                   std::move(factory), std::move(validateParameters));
}

bool PaletteCatalogStore::upsertPalette(std::string id, std::string displayName, std::string stops)
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    PaletteCatalogEntry record;
    record.kind = PaletteKind::Stopped;
    record.id = std::move(id);
    record.displayName = std::move(displayName);
    record.stops = std::move(stops);
    record.parameters = render::makeEmptyEffectParameterSchema();

    const std::optional<PaletteCatalogEntry> existingEntry = findPalette(record.id);
    if (existingEntry.has_value() && existingEntry->kind != PaletteKind::Stopped)
    {
        return false;
    }

    if (existingEntry.has_value() && *existingEntry == record)
    {
        return true;
    }

    if (!writeStoppedPaletteEntry(record))
    {
        return false;
    }

    return true;
}

bool PaletteCatalogStore::removePalette(const std::string_view paletteId)
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    if (!loadStoppedPalette(paletteId).has_value())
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

std::vector<PaletteCatalogEntry> PaletteCatalogStore::loadStoppedPalettes() const
{
    std::vector<PaletteCatalogEntry> entries;
    if (configManager_ == nullptr)
    {
        return entries;
    }

    const std::vector<std::string> keys = paletteEntryManager(*configManager_).listDocuments(PaletteManagementRoot);
    entries.reserve(keys.size());
    for (const std::string& key : keys)
    {
        std::optional<PaletteCatalogEntry> record = loadStoppedPalette(key);
        if (!record.has_value())
        {
            continue;
        }

        const bool duplicateId = std::any_of(entries.begin(), entries.end(), [&record](const PaletteCatalogEntry& entry)
                                             { return entry.id == record->id; });
        if (!duplicateId)
        {
            entries.push_back(std::move(*record));
        }
    }

    sortPalettes(entries);
    return entries;
}

std::optional<PaletteCatalogEntry> PaletteCatalogStore::loadStoppedPalette(const std::string_view paletteId) const
{
    if (configManager_ == nullptr || !isValidIdPattern(paletteId))
    {
        return std::nullopt;
    }

    if (findRegisteredPalette(paletteId) != nullptr)
    {
        return std::nullopt;
    }

    const std::optional<PaletteCatalogEntry> record =
        paletteEntryManager(*configManager_).read(paletteDocumentKey(paletteId));
    if (!record.has_value() || record->id != paletteId)
    {
        return std::nullopt;
    }

    PaletteCatalogEntry entry = *record;
    entry.parameters = render::makeEmptyEffectParameterSchema();
    return entry;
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
    return findRegisteredPalette(paletteId) != nullptr || loadStoppedPalette(paletteId).has_value();
}

const PaletteCatalogStore::PaletteRecord*
PaletteCatalogStore::findRegisteredPalette(const std::string_view paletteId) const
{
    for (const PaletteRecord& entry : registeredPaletteEntries_)
    {
        if (entry.entry.id == paletteId)
        {
            return &entry;
        }
    }

    return nullptr;
}

bool PaletteCatalogStore::registerPaletteInternal(std::string id, std::string displayName,
                                                  JsonDocument parameterSchema,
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

} // namespace lumalink