#include "kernel/PaletteCatalogStore.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cctype>
#include <limits>
#include <optional>
#include <string>
#include <unordered_set>

#include <LumaLinkPlatform.h>
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Generators.h"
#include "colors/palette/Sampling.h"
#include "render/PaletteDefinitions.h"

namespace LumaLink
{

namespace
{
[[nodiscard]] std::string defaultFallbackPaletteStops()
{
    return makeFullRangeStopPaletteSource("000000", "FFFFFF");
}

static constexpr std::string_view PaletteLibraryRoot = "palettes";
static constexpr std::string_view StoppedPaletteRoot = "palettes/stops";
static constexpr std::string_view PaletteCurationRoot = "palettes/curation";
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

[[nodiscard]] bool isPathSeparator(const char value)
{
    return value == '/' || value == '\\';
}

[[nodiscard]] RuntimePaletteHandle buildStopPalette(const std::string_view stops)
{
    return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(std::string(stops).c_str());
}

[[nodiscard]] RuntimePaletteHandle buildDefaultPalette()
{
    return buildStopPalette(defaultFallbackPaletteStops());
}

[[nodiscard]] RuntimePaletteFactory makeRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<lw::Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeTemporalRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<lw::Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomSmoothPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<lw::Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomCyclePaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<lw::Color>>();
        return palette;
    };
}

[[nodiscard]] Render::EffectParameterDescriptor
makeIntegerPaletteParameter(const std::string_view id, const std::string_view displayName,
                            const Render::EffectParameterControlType controlType, const int32_t initialValue,
                            const int32_t minValue, const int32_t maxValue)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = Render::EffectParameterValueType::Integer;
    descriptor.controlType = controlType;
    descriptor.initialValue = initialValue;
    descriptor.minValue = minValue;
    descriptor.maxValue = maxValue;
    return descriptor;
}

[[nodiscard]] std::vector<Render::EffectParameterDescriptor> makeRainbowPaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", Render::EffectParameterControlType::Numeric, 16, 0,
                                    255),
        makeIntegerPaletteParameter("saturation", "Saturation", Render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("brightness", "Brightness", Render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("hue_offset", "Hue Offset", Render::EffectParameterControlType::Slider, 0, 0, 255),
    };
}

[[nodiscard]] std::vector<Render::EffectParameterDescriptor> makeTemporalRainbowPaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", Render::EffectParameterControlType::Numeric, 16, 0,
                                    255),
        makeIntegerPaletteParameter("saturation", "Saturation", Render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("brightness", "Brightness", Render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("hue_offset", "Hue Offset", Render::EffectParameterControlType::Slider, 0, 0, 255),
        makeIntegerPaletteParameter("step_index", "Step Index", Render::EffectParameterControlType::Numeric, 0, 0,
                                    std::numeric_limits<int32_t>::max()),
    };
}

[[nodiscard]] std::vector<Render::EffectParameterDescriptor> makeRandomSmoothPaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", Render::EffectParameterControlType::Numeric, 8, 0, 255),
        makeIntegerPaletteParameter("seed", "Seed", Render::EffectParameterControlType::Numeric, 0, 0,
                                    std::numeric_limits<int32_t>::max()),
        makeIntegerPaletteParameter("progress_step", "Progress Step", Render::EffectParameterControlType::Slider, 12, 0,
                                    255),
    };
}

[[nodiscard]] std::vector<Render::EffectParameterDescriptor> makeRandomCyclePaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", Render::EffectParameterControlType::Numeric, 8, 0, 255),
        makeIntegerPaletteParameter("seed", "Seed", Render::EffectParameterControlType::Numeric, 0, 0,
                                    std::numeric_limits<int32_t>::max()),
        makeIntegerPaletteParameter("cycle_step", "Cycle Step", Render::EffectParameterControlType::Slider, 8, 0, 255),
    };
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

[[nodiscard]] bool stoppedPaletteLess(const StoppedPaletteRecord& left, const StoppedPaletteRecord& right)
{
    if (left.displayName != right.displayName)
    {
        return left.displayName < right.displayName;
    }

    return left.id < right.id;
}

} // namespace

PaletteCatalogStore::PaletteCatalogStore() = default;

PaletteCatalogStore::PaletteCatalogStore(lumalink::platform::filesystem::IFileSystem& filesystem)
    : filesystem_(&filesystem)
{
}

PaletteCatalogStore::~PaletteCatalogStore() = default;

bool PaletteCatalogStore::begin()
{
    if (initialized_)
    {
        return true;
    }

    registeredPalettes_.clear();
    stoppedPaletteEntries_.clear();
    homepagePaletteIds_.clear();
    catalogVersion_ = 0;
    libraryVersion_ = 0;

    if (!registerPaletteInternal("lw.random-cycle", "Random Cycle", makeRandomCyclePaletteParameters(),
                                 makeRandomCyclePaletteFactory()) ||
        !registerPaletteInternal("lw.random-smooth", "Random Smooth", makeRandomSmoothPaletteParameters(),
                                 makeRandomSmoothPaletteFactory()) ||
        !registerPaletteInternal("lw.rainbow", "Rainbow", makeRainbowPaletteParameters(),
                                 makeRainbowPaletteFactory()) ||
        !registerPaletteInternal("lw.temporal-rainbow", "Temporal Rainbow", makeTemporalRainbowPaletteParameters(),
                                 makeTemporalRainbowPaletteFactory()))
    {
        return false;
    }

    if (filesystem_ != nullptr)
    {
        if (!ensureDirectory(PaletteLibraryRoot) || !ensureDirectory(StoppedPaletteRoot) ||
            !ensureDirectory(PaletteCurationRoot) || !loadStoppedPalettes() || !loadHomepageCuration())
        {
            return false;
        }
    }

    catalogVersion_ = 1;
    libraryVersion_ = 1;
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
    entries.reserve(registeredPalettes_.size() + stoppedPaletteEntries_.size());
    for (const RegisteredPaletteRecord& record : registeredPalettes_)
    {
        entries.push_back(record.entry);
    }

    for (const PaletteCatalogEntry& entry : stoppedPaletteEntries_)
    {
        entries.push_back(entry);
    }

    sortPalettes(entries);
    return entries;
}

const PaletteCatalogEntry* PaletteCatalogStore::findPalette(const std::string_view paletteId) const
{
    for (const RegisteredPaletteRecord& palette : registeredPalettes_)
    {
        if (palette.entry.id == paletteId)
        {
            return &palette.entry;
        }
    }

    for (const PaletteCatalogEntry& palette : stoppedPaletteEntries_)
    {
        if (palette.id == paletteId)
        {
            return &palette;
        }
    }

    return nullptr;
}

uint64_t PaletteCatalogStore::catalogVersion() const
{
    return catalogVersion_;
}

uint64_t PaletteCatalogStore::libraryVersion() const
{
    return libraryVersion_;
}

std::vector<StoppedPaletteRecord> PaletteCatalogStore::stoppedPalettes() const
{
    std::vector<StoppedPaletteRecord> records;
    if (filesystem_ == nullptr)
    {
        return records;
    }

    const std::vector<std::string> keys = listDocumentKeys(StoppedPaletteRoot);
    records.reserve(keys.size());
    for (const std::string& key : keys)
    {
        const std::optional<StoppedPaletteRecord> record = loadStoppedPaletteRecord(key);
        if (!record.has_value() || record->id != key)
        {
            continue;
        }

        records.push_back(*record);
    }

    std::sort(records.begin(), records.end(), stoppedPaletteLess);
    return records;
}

std::optional<StoppedPaletteRecord> PaletteCatalogStore::findStoppedPalette(const std::string_view paletteId) const
{
    return loadStoppedPaletteRecord(paletteId);
}

std::span<const std::string> PaletteCatalogStore::homepagePaletteIds() const
{
    return std::span<const std::string>(homepagePaletteIds_.data(), homepagePaletteIds_.size());
}

RuntimePaletteHandle PaletteCatalogStore::createRegisteredPalette(const std::string_view paletteId) const
{
    const auto iterator =
        std::find_if(registeredPalettes_.begin(), registeredPalettes_.end(),
                     [paletteId](const RegisteredPaletteRecord& record) { return record.entry.id == paletteId; });
    if (iterator == registeredPalettes_.end() || !iterator->factory)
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

    if (const std::optional<StoppedPaletteRecord> record = findStoppedPalette(source); record.has_value())
    {
        RuntimePaletteHandle stoppedPalette = buildStopPalette(record->stops);
        return stoppedPalette != nullptr ? std::move(stoppedPalette) : buildDefaultPalette();
    }

    return buildDefaultPalette();
}

bool PaletteCatalogStore::registerPalette(std::string id, std::string displayName,
                                          std::vector<Render::EffectParameterDescriptor> parameters,
                                          RuntimePaletteFactory factory)
{
    if (!initialized_)
    {
        return false;
    }

    if (!registerPaletteInternal(std::move(id), std::move(displayName), std::move(parameters), std::move(factory)))
    {
        return false;
    }

    ++catalogVersion_;
    return true;
}

bool PaletteCatalogStore::upsertStoppedPalette(std::string id, std::string displayName, std::string stops)
{
    if (!initialized_ || filesystem_ == nullptr)
    {
        return false;
    }

    if (validateStoppedPaletteId(id).has_value() || validateStoppedPaletteDisplayName(displayName).has_value() ||
        validateStoppedPaletteStops(stops).has_value())
    {
        return false;
    }

    for (const RegisteredPaletteRecord& entry : registeredPalettes_)
    {
        if (entry.entry.id == id)
        {
            return false;
        }
    }

    StoppedPaletteRecord record{std::move(id), std::move(displayName), std::move(stops)};
    auto existingEntry = std::find_if(stoppedPaletteEntries_.begin(), stoppedPaletteEntries_.end(),
                                      [&record](const PaletteCatalogEntry& entry) { return entry.id == record.id; });
    const std::optional<StoppedPaletteRecord> existingRecord =
        existingEntry == stoppedPaletteEntries_.end() ? std::nullopt : loadStoppedPaletteRecord(record.id);
    if (existingRecord.has_value() && *existingRecord == record)
    {
        return true;
    }

    if (!writeStoppedPaletteDocument(record))
    {
        return false;
    }

    if (existingEntry != stoppedPaletteEntries_.end())
    {
        existingEntry->displayName = record.displayName;
        sortPalettes(stoppedPaletteEntries_);
    }
    else
    {
        PaletteCatalogEntry entry;
        entry.id = record.id;
        entry.displayName = record.displayName;
        stoppedPaletteEntries_.push_back(std::move(entry));
        sortPalettes(stoppedPaletteEntries_);
    }
    ++catalogVersion_;
    ++libraryVersion_;
    return true;
}

bool PaletteCatalogStore::removeStoppedPalette(const std::string_view paletteId)
{
    if (!initialized_ || filesystem_ == nullptr)
    {
        return false;
    }

    auto iterator = std::find_if(stoppedPaletteEntries_.begin(), stoppedPaletteEntries_.end(),
                                 [paletteId](const PaletteCatalogEntry& record) { return record.id == paletteId; });
    if (iterator == stoppedPaletteEntries_.end())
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

    if (!removeDocument(documentPathFor(StoppedPaletteRoot, paletteId)))
    {
        return false;
    }

    stoppedPaletteEntries_.erase(iterator);
    homepagePaletteIds_ = std::move(updatedHomepageIds);
    ++catalogVersion_;
    ++libraryVersion_;
    return true;
}

bool PaletteCatalogStore::setHomepagePaletteIds(std::vector<std::string> paletteIds)
{
    if (!initialized_ || filesystem_ == nullptr)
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
    ++libraryVersion_;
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

std::string PaletteCatalogStore::normalizePath(std::string_view path)
{
    std::string normalized(path.begin(), path.end());
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    return normalized;
}

std::string PaletteCatalogStore::relativeListedPath(std::string_view rootPath, std::string_view entryPath)
{
    std::string normalizedRoot = normalizePath(rootPath);
    while (!normalizedRoot.empty() && normalizedRoot.back() == '/')
    {
        normalizedRoot.pop_back();
    }

    std::string normalizedEntry = normalizePath(entryPath);
    if (!normalizedRoot.empty())
    {
        std::size_t rootIndex = std::string::npos;
        std::size_t searchIndex = 0;
        while (true)
        {
            const std::size_t candidateIndex = normalizedEntry.find(normalizedRoot, searchIndex);
            if (candidateIndex == std::string::npos)
            {
                break;
            }

            const std::size_t candidateEnd = candidateIndex + normalizedRoot.size();
            const bool beforeBoundary = candidateIndex == 0 || normalizedEntry[candidateIndex - 1] == '/';
            const bool afterBoundary = candidateEnd == normalizedEntry.size() || normalizedEntry[candidateEnd] == '/';
            if (beforeBoundary && afterBoundary)
            {
                rootIndex = candidateIndex;
                break;
            }

            searchIndex = candidateIndex + 1;
        }

        if (rootIndex != std::string::npos)
        {
            normalizedEntry.erase(0, rootIndex + normalizedRoot.size());
        }

        while (!normalizedEntry.empty() && normalizedEntry.front() == '/')
        {
            normalizedEntry.erase(normalizedEntry.begin());
        }
    }

    return normalizedEntry;
}

std::string PaletteCatalogStore::documentPathFor(std::string_view rootPath, std::string_view key)
{
    std::string documentKey(rootPath.begin(), rootPath.end());
    while (!documentKey.empty() && isPathSeparator(documentKey.back()))
    {
        documentKey.pop_back();
    }

    if (!key.empty())
    {
        if (!documentKey.empty())
        {
            documentKey.push_back('/');
        }

        documentKey.append(key.begin(), key.end());
    }

    return documentKey;
}

bool PaletteCatalogStore::ensureDirectory(std::string_view directoryPath) const
{
    if (filesystem_ == nullptr)
    {
        return false;
    }

    const std::string normalizedPath = normalizePath(directoryPath);
    if (normalizedPath.empty() || filesystem_->exists(normalizedPath.c_str()))
    {
        return true;
    }

    std::string currentPath;
    std::size_t index = 0;
    if (normalizedPath.size() >= 2 && normalizedPath[1] == ':')
    {
        currentPath = normalizedPath.substr(0, 2);
        index = 2;
        if (index < normalizedPath.size() && isPathSeparator(normalizedPath[index]))
        {
            currentPath.push_back(normalizedPath[index]);
            ++index;
        }
    }
    else if (!normalizedPath.empty() && isPathSeparator(normalizedPath.front()))
    {
        currentPath = "/";
        index = 1;
    }

    while (index <= normalizedPath.size())
    {
        const std::size_t separatorIndex = normalizedPath.find('/', index);
        const std::size_t segmentEnd = separatorIndex == std::string::npos ? normalizedPath.size() : separatorIndex;
        const std::string_view segment(normalizedPath.data() + index, segmentEnd - index);
        if (!segment.empty())
        {
            if (!currentPath.empty() && currentPath.back() != '/')
            {
                currentPath.push_back('/');
            }

            currentPath.append(segment.begin(), segment.end());
            if (!filesystem_->exists(currentPath.c_str()) && !filesystem_->mkdir(currentPath.c_str()))
            {
                return false;
            }
        }

        if (separatorIndex == std::string::npos)
        {
            break;
        }

        index = separatorIndex + 1;
    }

    return true;
}

bool PaletteCatalogStore::ensureParentDirectory(std::string_view filePath) const
{
    const std::string normalizedPath = normalizePath(filePath);
    const std::string::size_type separatorIndex = normalizedPath.find_last_of('/');
    if (separatorIndex == std::string::npos)
    {
        return true;
    }

    return ensureDirectory(normalizedPath.substr(0, separatorIndex));
}

std::vector<std::string> PaletteCatalogStore::listDocumentKeys(std::string_view rootPath) const
{
    std::vector<std::string> keys;
    if (filesystem_ == nullptr)
    {
        return keys;
    }

    const std::string root = documentPathFor(rootPath, {});
    if (!filesystem_->exists(root.c_str()))
    {
        return keys;
    }

    const bool listed = filesystem_->list(
        root,
        [&keys, &root](const lumalink::platform::filesystem::DirectoryEntry& entry)
        {
            const std::string relativePath = relativeListedPath(root, entry.path);
            if (!entry.isDirectory && !relativePath.empty())
            {
                keys.push_back(relativePath);
            }

            return true;
        },
        true);

    if (!listed)
    {
        return {};
    }

    std::sort(keys.begin(), keys.end());
    return keys;
}

std::optional<std::vector<uint8_t>> PaletteCatalogStore::readDocument(std::string_view documentPath) const
{
    if (filesystem_ == nullptr)
    {
        return std::nullopt;
    }

    const std::string normalizedPath = normalizePath(documentPath);
    if (!filesystem_->exists(normalizedPath.c_str()))
    {
        return std::nullopt;
    }

    lumalink::platform::filesystem::FileHandle file =
        filesystem_->open(normalizedPath, lumalink::platform::filesystem::FileOpenMode::Read);
    if (!file || file->isDirectory())
    {
        return std::nullopt;
    }

    std::vector<uint8_t> content;
    const std::optional<std::size_t> fileSize = file->size();
    if (fileSize.has_value())
    {
        content.resize(*fileSize);
        if (*fileSize > 0U)
        {
            const std::size_t bytesRead = file->readBytes(content.data(), content.size());
            content.resize(bytesRead);
        }
    }

    file->close();
    return content;
}

bool PaletteCatalogStore::writeDocument(std::string_view documentPath, std::span<const uint8_t> payload) const
{
    if (filesystem_ == nullptr)
    {
        return false;
    }

    const std::string finalPath = normalizePath(documentPath);
    if (!ensureParentDirectory(finalPath))
    {
        return false;
    }

    const std::string tempPath = finalPath + ".tmp";
    lumalink::platform::filesystem::FileHandle tempFile =
        filesystem_->open(tempPath, lumalink::platform::filesystem::FileOpenMode::Write);
    if (!tempFile || tempFile->isDirectory())
    {
        return false;
    }

    const std::size_t bytesWritten =
        payload.empty() ? 0U : tempFile->write(lumalink::span<const uint8_t>(payload.data(), payload.size()));
    const bool writeSucceeded = payload.empty() || bytesWritten == payload.size();

    tempFile->flush();
    tempFile->close();

    if (!writeSucceeded)
    {
        (void)filesystem_->remove(tempPath.c_str());
        return false;
    }

    if (filesystem_->exists(finalPath.c_str()) && !filesystem_->remove(finalPath.c_str()))
    {
        (void)filesystem_->remove(tempPath.c_str());
        return false;
    }

    if (!filesystem_->rename(tempPath.c_str(), finalPath.c_str()))
    {
        (void)filesystem_->remove(tempPath.c_str());
        return false;
    }

    return true;
}

bool PaletteCatalogStore::removeDocument(std::string_view documentPath) const
{
    if (filesystem_ == nullptr)
    {
        return false;
    }

    const std::string normalizedPath = normalizePath(documentPath);
    if (!filesystem_->exists(normalizedPath.c_str()))
    {
        return true;
    }

    return filesystem_->remove(normalizedPath.c_str());
}

bool PaletteCatalogStore::loadStoppedPalettes()
{
    if (filesystem_ == nullptr)
    {
        return true;
    }

    const std::vector<std::string> keys = listDocumentKeys(StoppedPaletteRoot);
    for (const std::string& key : keys)
    {
        const std::optional<std::vector<uint8_t>> content = readDocument(documentPathFor(StoppedPaletteRoot, key));
        if (!content.has_value())
        {
            continue;
        }

        JsonDocument document;
        if (!deserializeStoredDocument(document, std::span<const uint8_t>(content->data(), content->size())))
        {
            continue;
        }

        const std::optional<StoppedPaletteRecord> record = [&]() -> std::optional<StoppedPaletteRecord>
        {
            JsonObjectConst root = document.as<JsonObjectConst>();
            if (root.isNull())
            {
                return std::nullopt;
            }

            const char* id = root["id"] | "";
            const char* displayName = root["displayName"] | "";
            const char* stops = root["stops"] | "";
            if ((root["schemaVersion"] | 0) != 1 || std::string_view(root["kind"] | "") != "stopped-palette" ||
                validateStoppedPaletteId(id).has_value() ||
                validateStoppedPaletteDisplayName(displayName).has_value() ||
                validateStoppedPaletteStops(stops).has_value())
            {
                return std::nullopt;
            }

            return StoppedPaletteRecord{std::string(id), std::string(displayName), std::string(stops)};
        }();
        if (!record.has_value())
        {
            continue;
        }

        if (std::string_view(key) != record->id || paletteIdExists(record->id))
        {
            continue;
        }

        PaletteCatalogEntry entry;
        entry.id = record->id;
        entry.displayName = record->displayName;
        stoppedPaletteEntries_.push_back(std::move(entry));
    }

    sortPalettes(stoppedPaletteEntries_);
    return true;
}

std::optional<StoppedPaletteRecord>
PaletteCatalogStore::loadStoppedPaletteRecord(const std::string_view paletteId) const
{
    if (filesystem_ == nullptr || paletteId.empty())
    {
        return std::nullopt;
    }

    const std::optional<std::vector<uint8_t>> content = readDocument(documentPathFor(StoppedPaletteRoot, paletteId));
    if (!content.has_value())
    {
        return std::nullopt;
    }

    JsonDocument document;
    if (!deserializeStoredDocument(document, std::span<const uint8_t>(content->data(), content->size())))
    {
        return std::nullopt;
    }

    JsonObjectConst root = document.as<JsonObjectConst>();
    if (root.isNull())
    {
        return std::nullopt;
    }

    const char* id = root["id"] | "";
    const char* displayName = root["displayName"] | "";
    const char* stops = root["stops"] | "";
    if ((root["schemaVersion"] | 0) != 1 || std::string_view(root["kind"] | "") != "stopped-palette" ||
        validateStoppedPaletteId(id).has_value() || validateStoppedPaletteDisplayName(displayName).has_value() ||
        validateStoppedPaletteStops(stops).has_value())
    {
        return std::nullopt;
    }

    const std::optional<StoppedPaletteRecord> record =
        StoppedPaletteRecord{std::string(id), std::string(displayName), std::string(stops)};
    if (!record.has_value() || record->id != paletteId)
    {
        return std::nullopt;
    }

    return record;
}

bool PaletteCatalogStore::loadHomepageCuration()
{
    if (filesystem_ == nullptr)
    {
        return true;
    }

    const std::optional<std::vector<uint8_t>> content = readDocument(HomepageCurationDocument);
    if (!content.has_value())
    {
        homepagePaletteIds_.clear();
        return true;
    }

    JsonDocument document;
    if (!deserializeStoredDocument(document, std::span<const uint8_t>(content->data(), content->size())))
    {
        return true;
    }

    JsonObjectConst root = document.as<JsonObjectConst>();
    if (root.isNull())
    {
        return true;
    }

    const int schemaVersion = root["schemaVersion"] | 0;
    const char* kind = root["kind"] | "";
    if (schemaVersion != 1 || std::string_view(kind) != "palette-homepage-curation")
    {
        return true;
    }

    homepagePaletteIds_.clear();
    JsonArrayConst ids = root["paletteIds"].as<JsonArrayConst>();
    for (JsonVariantConst value : ids)
    {
        const char* paletteId = value | "";
        if (paletteId[0] != '\0')
        {
            homepagePaletteIds_.push_back(std::string(paletteId));
        }
    }

    normalizeHomepagePaletteIds(homepagePaletteIds_);
    return true;
}

bool PaletteCatalogStore::writeStoppedPaletteDocument(const StoppedPaletteRecord& record) const
{
    if (filesystem_ == nullptr)
    {
        return false;
    }

    JsonDocument document;
    JsonObject root = document.to<JsonObject>();
    root["schemaVersion"] = 1;
    root["kind"] = "stopped-palette";
    root["id"] = record.id;
    root["displayName"] = record.displayName;
    root["stops"] = record.stops;

    const std::optional<std::vector<uint8_t>> payload = serializeStoredDocument(document);
    if (!payload.has_value())
    {
        return false;
    }

    return writeDocument(documentPathFor(StoppedPaletteRoot, record.id),
                         std::span<const uint8_t>(payload->data(), payload->size()));
}

bool PaletteCatalogStore::writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const
{
    if (filesystem_ == nullptr)
    {
        return false;
    }

    JsonDocument document;
    JsonObject root = document.to<JsonObject>();
    root["schemaVersion"] = 1;
    root["kind"] = "palette-homepage-curation";
    JsonArray ids = root["paletteIds"].to<JsonArray>();
    for (const std::string& paletteId : paletteIds)
    {
        ids.add(paletteId);
    }

    const std::optional<std::vector<uint8_t>> payload = serializeStoredDocument(document);
    if (!payload.has_value())
    {
        return false;
    }

    return writeDocument(HomepageCurationDocument, std::span<const uint8_t>(payload->data(), payload->size()));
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
    for (const RegisteredPaletteRecord& entry : registeredPalettes_)
    {
        if (entry.entry.id == paletteId)
        {
            return true;
        }
    }

    for (const PaletteCatalogEntry& record : stoppedPaletteEntries_)
    {
        if (record.id == paletteId)
        {
            return true;
        }
    }

    return false;
}

bool PaletteCatalogStore::registerPaletteInternal(std::string id, std::string displayName,
                                                  std::vector<Render::EffectParameterDescriptor> parameters,
                                                  RuntimePaletteFactory factory)
{
    if (id.empty() || displayName.empty() || !isValidPaletteId(id) || !factory)
    {
        return false;
    }

    for (const Render::EffectParameterDescriptor& parameter : parameters)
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

    RegisteredPaletteRecord palette;
    palette.entry.id = std::move(id);
    palette.entry.displayName = std::move(displayName);
    palette.entry.parameters = std::move(parameters);
    palette.factory = std::move(factory);

    registeredPalettes_.push_back(std::move(palette));
    std::sort(registeredPalettes_.begin(), registeredPalettes_.end(),
              [](const RegisteredPaletteRecord& left, const RegisteredPaletteRecord& right)
              { return paletteLess(left.entry, right.entry); });
    return true;
}

} // namespace LumaLink