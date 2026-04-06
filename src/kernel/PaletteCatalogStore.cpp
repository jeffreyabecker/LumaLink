#include "kernel/PaletteCatalogStore.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cctype>
#include <limits>
#include <optional>
#include <string>
#include <unordered_set>

#include "platform/HttpServerAdvancedCompat.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Generators.h"
#include "colors/palette/Sampling.h"
#include "render/PaletteDefinitions.h"

namespace PicoLED
{

namespace
{
[[nodiscard]] std::string defaultFallbackPaletteStops()
{
    return makeFullRangeStopPaletteSource("000000", "FFFFFF");
}

static constexpr std::string_view PaletteLibraryRoot = "preset-store/palettes";
static constexpr std::string_view StoppedPaletteRoot = "preset-store/palettes/stops";
static constexpr std::string_view PaletteCurationRoot = "preset-store/palettes/curation";
static constexpr std::string_view HomepageCurationDocument = "preset-store/palettes/curation/homepage";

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
    return ::lw::colors::palettes::Palette<Color>::parseDynamic(std::string(stops).c_str());
}

[[nodiscard]] RuntimePaletteHandle buildDefaultPalette()
{
    return buildStopPalette(defaultFallbackPaletteStops());
}

[[nodiscard]] RuntimePaletteFactory makeRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeTemporalRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomSmoothPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomCyclePaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<Color>>();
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

PaletteCatalogStore::PaletteCatalogStore(IFileSystem& filesystem) : filesystem_(&filesystem)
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
    stoppedPalettes_.clear();
    homepagePaletteIds_.clear();
    palettes_.clear();
    paletteFactoryById_.clear();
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

    rebuildVisibleCatalog();

    catalogVersion_ = 1;
    libraryVersion_ = 1;
    initialized_ = true;
    return true;
}

bool PaletteCatalogStore::ready() const
{
    return initialized_;
}

std::span<const PaletteCatalogEntry> PaletteCatalogStore::palettes() const
{
    return std::span<const PaletteCatalogEntry>(palettes_.data(), palettes_.size());
}

const PaletteCatalogEntry* PaletteCatalogStore::findPalette(const std::string_view paletteId) const
{
    for (const PaletteCatalogEntry& palette : palettes_)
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

std::span<const StoppedPaletteRecord> PaletteCatalogStore::stoppedPalettes() const
{
    return std::span<const StoppedPaletteRecord>(stoppedPalettes_.data(), stoppedPalettes_.size());
}

const StoppedPaletteRecord* PaletteCatalogStore::findStoppedPalette(const std::string_view paletteId) const
{
    for (const StoppedPaletteRecord& record : stoppedPalettes_)
    {
        if (record.id == paletteId)
        {
            return &record;
        }
    }

    return nullptr;
}

std::span<const std::string> PaletteCatalogStore::homepagePaletteIds() const
{
    return std::span<const std::string>(homepagePaletteIds_.data(), homepagePaletteIds_.size());
}

RuntimePaletteHandle PaletteCatalogStore::createRegisteredPalette(const std::string_view paletteId) const
{
    const auto iterator = paletteFactoryById_.find(std::string(paletteId));
    if (iterator == paletteFactoryById_.end())
    {
        return nullptr;
    }

    if (!iterator->second)
    {
        return nullptr;
    }

    return iterator->second();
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

    if (const StoppedPaletteRecord* record = findStoppedPalette(source); record != nullptr)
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

    rebuildVisibleCatalog();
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

    for (const PaletteCatalogEntry& entry : registeredPalettes_)
    {
        if (entry.id == id)
        {
            return false;
        }
    }

    StoppedPaletteRecord record{std::move(id), std::move(displayName), std::move(stops)};
    if (!writeStoppedPaletteDocument(record))
    {
        return false;
    }

    bool changed = true;
    for (StoppedPaletteRecord& existing : stoppedPalettes_)
    {
        if (existing.id == record.id)
        {
            if (existing == record)
            {
                changed = false;
            }
            else
            {
                existing = record;
                sortStoppedPalettes();
                rebuildVisibleCatalog();
            }

            if (changed)
            {
                ++catalogVersion_;
                ++libraryVersion_;
            }

            return true;
        }
    }

    stoppedPalettes_.push_back(std::move(record));
    sortStoppedPalettes();
    rebuildVisibleCatalog();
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

    auto iterator = std::find_if(stoppedPalettes_.begin(), stoppedPalettes_.end(),
                                 [paletteId](const StoppedPaletteRecord& record) { return record.id == paletteId; });
    if (iterator == stoppedPalettes_.end())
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

    stoppedPalettes_.erase(iterator);
    homepagePaletteIds_ = std::move(updatedHomepageIds);
    rebuildVisibleCatalog();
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
        [&keys, &root](const DirectoryEntry& entry)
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

std::optional<std::string> PaletteCatalogStore::readDocument(std::string_view documentPath) const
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

    FileHandle file = filesystem_->open(normalizedPath, FileOpenMode::Read);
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
    return std::string(content.begin(), content.end());
}

bool PaletteCatalogStore::writeDocument(std::string_view documentPath, std::string_view payload) const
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
    FileHandle tempFile = filesystem_->open(tempPath, FileOpenMode::Write);
    if (!tempFile || tempFile->isDirectory())
    {
        return false;
    }

    const auto* bytes = reinterpret_cast<const uint8_t*>(payload.data());
    const std::size_t bytesWritten = payload.empty()
        ? 0U
        : tempFile->write(HttpServerAdvanced::span<const uint8_t>(bytes, payload.size()));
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
        const std::optional<std::string> content = readDocument(documentPathFor(StoppedPaletteRoot, key));
        if (!content.has_value())
        {
            continue;
        }

        JsonDocument document;
        if (deserializeJson(document, *content) != DeserializationError::Ok)
        {
            continue;
        }

        JsonObjectConst root = document.as<JsonObjectConst>();
        if (root.isNull())
        {
            continue;
        }

        const int schemaVersion = root["schemaVersion"] | 0;
        const char* kind = root["kind"] | "";
        const char* id = root["id"] | "";
        const char* displayName = root["displayName"] | "";
        const char* stops = root["stops"] | "";
        if (schemaVersion != 1 || std::string_view(kind) != "stopped-palette")
        {
            continue;
        }

        if (validateStoppedPaletteId(id).has_value() || validateStoppedPaletteDisplayName(displayName).has_value() ||
            validateStoppedPaletteStops(stops).has_value())
        {
            continue;
        }

        if (std::string_view(key) != id || paletteIdExists(id))
        {
            continue;
        }

        stoppedPalettes_.push_back(StoppedPaletteRecord{std::string(id), std::string(displayName), std::string(stops)});
    }

    sortStoppedPalettes();
    return true;
}

bool PaletteCatalogStore::loadHomepageCuration()
{
    if (filesystem_ == nullptr)
    {
        return true;
    }

    const std::optional<std::string> content = readDocument(HomepageCurationDocument);
    if (!content.has_value())
    {
        homepagePaletteIds_.clear();
        return true;
    }

    JsonDocument document;
    if (deserializeJson(document, *content) != DeserializationError::Ok)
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

    std::string payload;
    serializeJson(document, payload);
    payload.push_back('\n');

    return writeDocument(documentPathFor(StoppedPaletteRoot, record.id), payload);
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

    std::string payload;
    serializeJson(document, payload);
    payload.push_back('\n');

    return writeDocument(HomepageCurationDocument, payload);
}

void PaletteCatalogStore::rebuildVisibleCatalog()
{
    palettes_.clear();
    palettes_.reserve(registeredPalettes_.size() + stoppedPalettes_.size());
    for (const PaletteCatalogEntry& entry : registeredPalettes_)
    {
        palettes_.push_back(entry);
    }

    for (const StoppedPaletteRecord& record : stoppedPalettes_)
    {
        PaletteCatalogEntry entry;
        entry.id = record.id;
        entry.displayName = record.displayName;
        palettes_.push_back(std::move(entry));
    }

    sortPalettes(palettes_);
}

void PaletteCatalogStore::sortStoppedPalettes()
{
    std::sort(stoppedPalettes_.begin(), stoppedPalettes_.end(), stoppedPaletteLess);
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
    for (const PaletteCatalogEntry& entry : registeredPalettes_)
    {
        if (entry.id == paletteId)
        {
            return true;
        }
    }

    for (const StoppedPaletteRecord& record : stoppedPalettes_)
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

    PaletteCatalogEntry palette;
    palette.id = std::move(id);
    palette.displayName = std::move(displayName);
    palette.parameters = std::move(parameters);

    const std::string paletteId = palette.id;
    registeredPalettes_.push_back(std::move(palette));
    sortPalettes(registeredPalettes_);
    paletteFactoryById_[paletteId] = std::move(factory);
    return true;
}

} // namespace PicoLED