#include "kernel/PaletteCatalogStore.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <unordered_set>

#include "kernel/ConfigurationManager.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"

namespace lumalink
{

namespace
{
[[nodiscard]] std::string defaultFallbackPaletteStops()
{
    return makeFullRangeStopPaletteSource("000000", "FFFFFF");
}

static constexpr std::string_view StoppedPaletteRoot = "palettes/stops";
static constexpr std::string_view HomepageCurationDocument = "palettes/curation/homepage";

[[nodiscard]] bool isPaletteIdSeparator(const char value)
{
    return value == '-' || value == '.';
}

[[nodiscard]] bool isValidPaletteId(const std::string_view id)
{
    if (id.empty())
    {
        return false;
    }

    bool previousDash = false;
    for (std::size_t index = 0; index < id.size(); ++index)
    {
        const char current = id[index];
        if (isPaletteIdSeparator(current))
        {
            if (index == 0 || index + 1 == id.size() || previousDash)
            {
                return false;
            }

            previousDash = true;
            continue;
        }

        const unsigned char currentCharacter = static_cast<unsigned char>(current);
        if (std::islower(currentCharacter) == 0 && std::isdigit(currentCharacter) == 0)
        {
            return false;
        }

        previousDash = false;
    }

    return true;
}

[[nodiscard]] RuntimePaletteHandle buildStopPalette(const std::string_view stops)
{
    return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(std::string(stops).c_str());
}

[[nodiscard]] RuntimePaletteHandle buildDefaultPalette()
{
    return buildStopPalette(defaultFallbackPaletteStops());
}

[[nodiscard]] bool paletteLess(const PaletteCatalogEntry& left, const PaletteCatalogEntry& right)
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

[[nodiscard]] bool deserializeStoredDocument(JsonDocument& document, const std::span<const uint8_t> payload)
{
    if (payload.empty())
    {
        return false;
    }

    return deserializeMsgPack(document, payload.data(), payload.size()) == DeserializationError::Ok;
}

[[nodiscard]] std::optional<std::vector<uint8_t>> serializeStoredDocument(const JsonDocument& document)
{
    const std::size_t contentSize = measureMsgPack(document);
    std::vector<uint8_t> content(contentSize);
    const std::size_t bytesWritten = serializeMsgPack(document, content.data(), content.size());
    if (bytesWritten != content.size())
    {
        return std::nullopt;
    }

    return content;
}

template <typename TDocument, typename TSpec>
[[nodiscard]] std::optional<TDocument> deserializeStoredModel(const JsonDocument& document)
{
    const auto decoded = lumalink::json::deserialize<TDocument, TSpec>(document.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        return std::nullopt;
    }

    return *decoded;
}

template <typename TSpec, typename TDocument>
[[nodiscard]] std::optional<std::vector<uint8_t>> serializeStoredModel(const TDocument& documentModel)
{
    JsonDocument document;
    const auto encoded = lumalink::json::serialize<TSpec>(documentModel, document);
    if (!encoded.has_value())
    {
        return std::nullopt;
    }

    return serializeStoredDocument(document);
}

} // namespace

PaletteCatalogStore::PaletteCatalogStore() = default;

PaletteCatalogStore::PaletteCatalogStore(ConfigurationManager& configManager) : configManager_(&configManager)
{
}

PaletteCatalogStore::~PaletteCatalogStore() = default;

bool PaletteCatalogStore::begin()
{
    if (initialized_)
    {
        return true;
    }

    paletteEntries_.erase(std::remove_if(paletteEntries_.begin(), paletteEntries_.end(),
                                         [](const PaletteRecord& record)
                                         { return record.entry.kind == PaletteKind::Stopped; }),
                         paletteEntries_.end());
    homepagePaletteIds_.clear();

    if (configManager_ != nullptr)
    {
        if (!loadStoppedPalettes() || !loadHomepageCuration())
        {
            return false;
        }
    }

    initialized_ = true;
    return true;
}

bool PaletteCatalogStore::ready() const
{
    return initialized_;
}

std::vector<PaletteCatalogEntry> PaletteCatalogStore::palettes() const
{
    std::vector<PaletteCatalogEntry> entries;
    entries.reserve(paletteEntries_.size());
    for (const PaletteRecord& record : paletteEntries_)
    {
        entries.push_back(record.entry);
    }

    sortPalettes(entries);
    return entries;
}

const PaletteCatalogEntry* PaletteCatalogStore::findPalette(const std::string_view paletteId) const
{
    return findPaletteEntry(paletteId);
}

std::vector<PaletteCatalogEntry> PaletteCatalogStore::stoppedPalettes() const
{
    std::vector<PaletteCatalogEntry> entries;
    for (const PaletteRecord& record : paletteEntries_)
    {
        if (record.entry.kind == PaletteKind::Stopped)
        {
            entries.push_back(record.entry);
        }
    }

    return entries;
}

std::optional<PaletteCatalogEntry> PaletteCatalogStore::findStoppedPalette(const std::string_view paletteId) const
{
    const PaletteCatalogEntry* entry = findPaletteEntry(paletteId);
    if (entry == nullptr || entry->kind != PaletteKind::Stopped)
    {
        return std::nullopt;
    }

    return *entry;
}

std::span<const std::string> PaletteCatalogStore::homepagePaletteIds() const
{
    return std::span<const std::string>(homepagePaletteIds_.data(), homepagePaletteIds_.size());
}

RuntimePaletteHandle PaletteCatalogStore::createRegisteredPalette(const std::string_view paletteId) const
{
    const auto iterator =
        std::find_if(paletteEntries_.begin(), paletteEntries_.end(),
                     [paletteId](const PaletteRecord& record)
                     { return record.entry.kind == PaletteKind::Generator && record.entry.id == paletteId; });
    if (iterator == paletteEntries_.end() || !iterator->factory)
    {
        return nullptr;
    }

    return iterator->factory();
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

    if (const std::optional<PaletteCatalogEntry> record = findStoppedPalette(source);
        record.has_value() && record->stops.has_value())
    {
        RuntimePaletteHandle stoppedPalette = buildStopPalette(*record->stops);
        return stoppedPalette != nullptr ? std::move(stoppedPalette) : buildDefaultPalette();
    }

    return buildDefaultPalette();
}

bool PaletteCatalogStore::registerPalette(std::string id, std::string displayName,
                                          std::vector<render::EffectParameterDescriptor> parameters,
                                          RuntimePaletteFactory factory)
{
    return registerPaletteInternal(std::move(id), std::move(displayName), std::move(parameters), std::move(factory));
}

bool PaletteCatalogStore::upsertStoppedPalette(std::string id, std::string displayName, std::string stops)
{
    if (!initialized_ || configManager_ == nullptr)
    {
        return false;
    }

    if (validateStoppedPaletteId(id).has_value() || validateStoppedPaletteDisplayName(displayName).has_value() ||
        validateStoppedPaletteStops(stops).has_value())
    {
        return false;
    }

    PaletteCatalogEntry record;
    record.kind = PaletteKind::Stopped;
    record.id = std::move(id);
    record.displayName = std::move(displayName);
    record.stops = std::move(stops);

    PaletteCatalogEntry* existingEntry = findPaletteEntry(record.id);
    if (existingEntry != nullptr && existingEntry->kind != PaletteKind::Stopped)
    {
        return false;
    }

    if (existingEntry != nullptr && *existingEntry == record)
    {
        return true;
    }

    if (!writeStoppedPaletteEntry(record))
    {
        return false;
    }

    if (existingEntry != nullptr)
    {
        *existingEntry = record;
    }
    else
    {
        paletteEntries_.push_back(PaletteRecord{std::move(record), RuntimePaletteFactory{}});
    }

    std::sort(paletteEntries_.begin(), paletteEntries_.end(),
              [](const PaletteRecord& left, const PaletteRecord& right)
              { return paletteLess(left.entry, right.entry); });
    return true;
}

bool PaletteCatalogStore::removeStoppedPalette(const std::string_view paletteId)
{
    if (!initialized_ || configManager_ == nullptr)
    {
        return false;
    }

    const auto iterator = std::find_if(paletteEntries_.begin(), paletteEntries_.end(),
                                       [paletteId](const PaletteRecord& record)
                                       {
                                           return record.entry.kind == PaletteKind::Stopped &&
                                                  record.entry.id == paletteId;
                                       });
    if (iterator == paletteEntries_.end())
    {
        return true;
    }

    std::vector<std::string> updatedHomepageIds = homepagePaletteIds_;
    updatedHomepageIds.erase(std::remove(updatedHomepageIds.begin(), updatedHomepageIds.end(), std::string(paletteId)),
                             updatedHomepageIds.end());
    if (updatedHomepageIds != homepagePaletteIds_ && !writeHomepageCurationDocument(updatedHomepageIds))
    {
        return false;
    }

    if (!configManager_->removeDocument(ConfigurationManager::documentKeyFor(StoppedPaletteRoot, paletteId)))
    {
        return false;
    }

    paletteEntries_.erase(iterator);
    homepagePaletteIds_ = std::move(updatedHomepageIds);
    return true;
}

bool PaletteCatalogStore::setHomepagePaletteIds(std::vector<std::string> paletteIds)
{
    if (!initialized_ || configManager_ == nullptr)
    {
        return false;
    }

    normalizeHomepagePaletteIds(paletteIds);
    if (homepagePaletteIds_ == paletteIds)
    {
        return true;
    }

    if (!writeHomepageCurationDocument(paletteIds))
    {
        return false;
    }

    homepagePaletteIds_ = std::move(paletteIds);
    return true;
}

std::optional<std::string> PaletteCatalogStore::validateStoppedPaletteId(const std::string_view id)
{
    if (id.empty())
    {
        return std::string("Palette id must not be empty");
    }

    if (!isValidPaletteId(id))
    {
        return std::string("Palette id contains unsupported characters");
    }

    return std::nullopt;
}

std::optional<std::string> PaletteCatalogStore::validateStoppedPaletteDisplayName(const std::string_view displayName)
{
    if (displayName.empty())
    {
        return std::string("Palette display name must not be empty");
    }

    return std::nullopt;
}

std::optional<std::string> PaletteCatalogStore::validateStoppedPaletteStops(const std::string_view stops)
{
    if (stops.empty())
    {
        return std::string("Palette stops must not be empty");
    }

    if (!paletteSourceLooksLikeStops(stops))
    {
        return std::string("Palette stops must use the stop-string format");
    }

    return std::nullopt;
}

bool PaletteCatalogStore::loadStoppedPalettes()
{
    if (configManager_ == nullptr)
    {
        return true;
    }

    const std::vector<std::string> keys = configManager_->listDocuments(StoppedPaletteRoot);
    for (const std::string& key : keys)
    {
        ConfigDocument storedDocument =
            configManager_->readDocument(ConfigurationManager::documentKeyFor(StoppedPaletteRoot, key));
        if (!storedDocument.exists)
        {
            continue;
        }

        JsonDocument document;
        if (!deserializeStoredDocument(document,
                                       std::span<const uint8_t>(storedDocument.content.data(),
                                                                storedDocument.content.size())))
        {
            continue;
        }

        const std::optional<PaletteCatalogEntry> record =
            deserializeStoredModel<PaletteCatalogEntry, PaletteCatalogEntrySpec>(document);
        if (!record.has_value() || record->kind != PaletteKind::Stopped ||
            validateStoppedPaletteId(record->id).has_value() ||
            validateStoppedPaletteDisplayName(record->displayName).has_value() || !record->stops.has_value() ||
            validateStoppedPaletteStops(*record->stops).has_value())
        {
            continue;
        }

        if (std::string_view(key) != record->id || paletteIdExists(record->id))
        {
            continue;
        }

        PaletteCatalogEntry entry = *record;
        entry.parameters.clear();
        paletteEntries_.push_back(PaletteRecord{std::move(entry), RuntimePaletteFactory{}});
    }

    std::sort(paletteEntries_.begin(), paletteEntries_.end(),
              [](const PaletteRecord& left, const PaletteRecord& right)
              { return paletteLess(left.entry, right.entry); });
    return true;
}

bool PaletteCatalogStore::loadHomepageCuration()
{
    if (configManager_ == nullptr)
    {
        return true;
    }

    ConfigDocument storedDocument = configManager_->readDocument(HomepageCurationDocument);
    if (!storedDocument.exists)
    {
        homepagePaletteIds_.clear();
        return true;
    }

    JsonDocument document;
    if (!deserializeStoredDocument(document,
                                   std::span<const uint8_t>(storedDocument.content.data(),
                                                            storedDocument.content.size())))
    {
        return true;
    }

    const std::optional<HomepagePaletteCurationDocument> curationDocument =
        deserializeStoredModel<HomepagePaletteCurationDocument, HomepagePaletteCurationDocumentSpec>(document);
    if (!curationDocument.has_value())
    {
        return true;
    }

    homepagePaletteIds_ = curationDocument->paletteIds;

    normalizeHomepagePaletteIds(homepagePaletteIds_);
    return true;
}

bool PaletteCatalogStore::writeStoppedPaletteEntry(const PaletteCatalogEntry& record) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    const std::optional<std::vector<uint8_t>> payload = serializeStoredModel<PaletteCatalogEntrySpec>(record);
    if (!payload.has_value())
    {
        return false;
    }

    return configManager_->writeDocument(ConfigurationManager::documentKeyFor(StoppedPaletteRoot, record.id),
                                         std::span<const uint8_t>(payload->data(), payload->size()));
}

bool PaletteCatalogStore::writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    const HomepagePaletteCurationDocument document{1, "palette-homepage-curation", paletteIds};

    const std::optional<std::vector<uint8_t>> payload =
        serializeStoredModel<HomepagePaletteCurationDocumentSpec>(document);
    if (!payload.has_value())
    {
        return false;
    }

    return configManager_->writeDocument(HomepageCurationDocument,
                                         std::span<const uint8_t>(payload->data(), payload->size()));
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
    return findPaletteEntry(paletteId) != nullptr;
}

const PaletteCatalogEntry* PaletteCatalogStore::findPaletteEntry(const std::string_view paletteId) const
{
    for (const PaletteRecord& entry : paletteEntries_)
    {
        if (entry.entry.id == paletteId)
        {
            return &entry.entry;
        }
    }

    return nullptr;
}

PaletteCatalogEntry* PaletteCatalogStore::findPaletteEntry(const std::string_view paletteId)
{
    for (PaletteRecord& entry : paletteEntries_)
    {
        if (entry.entry.id == paletteId)
        {
            return &entry.entry;
        }
    }

    return nullptr;
}

bool PaletteCatalogStore::registerPaletteInternal(std::string id, std::string displayName,
                                                  std::vector<render::EffectParameterDescriptor> parameters,
                                                  RuntimePaletteFactory factory)
{
    if (id.empty() || displayName.empty() || !isValidPaletteId(id) || !factory)
    {
        return false;
    }

    for (const render::EffectParameterDescriptor& parameter : parameters)
    {
        if (!parameter.isValid())
        {
            return false;
        }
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
    palette.entry.parameters = std::move(parameters);
    palette.factory = std::move(factory);

    paletteEntries_.push_back(std::move(palette));
    std::sort(paletteEntries_.begin(), paletteEntries_.end(),
              [](const PaletteRecord& left, const PaletteRecord& right)
              { return paletteLess(left.entry, right.entry); });
    return true;
}

} // namespace lumalink