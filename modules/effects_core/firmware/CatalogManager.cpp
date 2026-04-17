#include "modules/effects_core/firmware/CatalogManager.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "ConfigurationManager.h"
#include "modules/effects_core/firmware/CatalogSpecs.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"

namespace lumalink::effects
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

RuntimePaletteHandle buildDefaultPalette()
{
    const std::string stops = defaultFallbackPaletteStops();
    return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(stops.c_str());
}

bool paletteLess(const PaletteRegistration& left, const PaletteRegistration& right)
{
    if (left.displayName != right.displayName)
    {
        return left.displayName < right.displayName;
    }

    return left.id < right.id;
}

void sortPalettes(std::vector<PaletteRegistration>& palettes)
{
    std::sort(palettes.begin(), palettes.end(), paletteLess);
}

PaletteRegistration makeStoppedPaletteRegistration(PaletteRegistration registration)
{
    registration.kind = PaletteKind::Stopped;
    registration.parameters = makeEmptyEffectParameterSchema();
    registration.validateParameters = makeObjectParameterValidator();

    if (registration.stops.has_value())
    {
        const std::string stopSource = *registration.stops;
        registration.factory = [stopSource]() -> RuntimePaletteHandle
        { return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(stopSource.c_str()); };
    }
    else
    {
        registration.factory = {};
    }

    return registration;
}

} // namespace

// CatalogManager - Effect Manager implementation
CatalogManager::CatalogManager() = default;

CatalogManager::CatalogManager(ConfigurationManager& configManager) : configManager_(&configManager)
{
}

CatalogManager::~CatalogManager() = default;

bool CatalogManager::registerEffect(EffectRegistration registration)
{
    if (!registration.isValid() || findEffect(registration.id) != nullptr)
    {
        return false;
    }

    registrations_.push_back(std::move(registration));
    return true;
}

const EffectRegistration* CatalogManager::findEffect(std::string_view effectId) const
{
    for (const EffectRegistration& registration : registrations_)
    {
        if (registration.id == effectId)
        {
            return &registration;
        }
    }

    return nullptr;
}

std::span<const EffectRegistration> CatalogManager::effects() const
{
    return std::span<const EffectRegistration>(registrations_.data(), registrations_.size());
}

lumalink::render::BaseEffectPtr CatalogManager::createEffect(std::string_view effectId) const
{
    const EffectRegistration* registration = findEffect(effectId);
    if (registration)
    {
        return registration->factory();
    }
    return std::make_unique<render::NilEffect>();
}

// CatalogManager - Palette Catalog Store implementation
std::vector<PaletteRegistration> CatalogManager::palettes() const
{
    ensureStoppedPalettesLoaded();

    std::vector<PaletteRegistration> entries = registeredPaletteEntries_;
    sortPalettes(entries);
    return entries;
}

std::optional<PaletteRegistration> CatalogManager::findPalette(const std::string_view paletteId) const
{
    ensureStoppedPalettesLoaded();

    for (const PaletteRegistration& registeredPalette : registeredPaletteEntries_)
    {
        if (registeredPalette.id == paletteId)
        {
            return registeredPalette;
        }
    }

    return std::nullopt;
}

std::vector<std::string> CatalogManager::homepagePaletteIds() const
{
    return loadHomepageCuration();
}

RuntimePaletteHandle CatalogManager::createPalette(const std::string_view source) const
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
                            [source](const PaletteRegistration& registration)
                            { return registration.id == source && registration.factory != nullptr; });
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

bool CatalogManager::registerPalette(std::string id, std::string displayName, JsonDocument parameterSchema,
                                     RuntimePaletteFactory factory, ParameterValidationCallback validateParameters)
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

    PaletteRegistration palette;
    palette.kind = PaletteKind::Generator;
    palette.id = std::move(id);
    palette.displayName = std::move(displayName);
    if (parameterSchema.as<JsonVariantConst>().is<JsonObjectConst>())
    {
        palette.parameters = std::move(parameterSchema);
    }
    else
    {
        palette.parameters = makeEmptyEffectParameterSchema();
    }
    palette.validateParameters = std::move(validateParameters);
    palette.factory = std::move(factory);

    registeredPaletteEntries_.push_back(std::move(palette));
    sortPalettes(registeredPaletteEntries_);
    return true;
}

bool CatalogManager::upsertPalette(std::string id, std::string displayName, std::string stops)
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    ensureStoppedPalettesLoaded();

    PaletteRegistration record;
    record.kind = PaletteKind::Stopped;
    record.id = std::move(id);
    record.displayName = std::move(displayName);
    record.stops = std::move(stops);
    record.parameters = makeEmptyEffectParameterSchema();

    auto existing = std::find_if(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
                                 [&record](const PaletteRegistration& entry) { return entry.id == record.id; });
    if (existing != registeredPaletteEntries_.end() && existing->kind != PaletteKind::Stopped)
    {
        return false;
    }

    if (existing != registeredPaletteEntries_.end() && *existing == record)
    {
        return true;
    }

    if (!writeStoppedPaletteEntry(record))
    {
        return false;
    }

    PaletteRegistration stoppedRecord = makeStoppedPaletteRegistration(std::move(record));

    if (existing != registeredPaletteEntries_.end())
    {
        *existing = std::move(stoppedRecord);
    }
    else
    {
        registeredPaletteEntries_.push_back(std::move(stoppedRecord));
    }

    sortPalettes(registeredPaletteEntries_);

    return true;
}

bool CatalogManager::removePalette(const std::string_view paletteId)
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    ensureStoppedPalettesLoaded();

    auto existing = std::find_if(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
                                 [paletteId](const PaletteRegistration& entry) { return entry.id == paletteId; });
    if (existing == registeredPaletteEntries_.end() || existing->kind != PaletteKind::Stopped)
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

    if (!configManager_->removeDocumentModel(paletteDocumentKey(paletteId)))
    {
        return false;
    }

    registeredPaletteEntries_.erase(existing);
    return true;
}

bool CatalogManager::setHomepagePaletteIds(std::vector<std::string> paletteIds)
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

void CatalogManager::ensureStoppedPalettesLoaded() const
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

    const std::vector<std::string> keys = configManager_->listDocuments(PaletteManagementRoot);
    registeredPaletteEntries_.reserve(registeredPaletteEntries_.size() + keys.size());
    for (const std::string& key : keys)
    {
        const std::optional<PaletteRegistration> record =
            configManager_->readDocumentModel<PaletteRegistration, StoppedPaletteRegistrationSpec>(
                paletteDocumentKey(key));
        if (!record.has_value() || record->id != key)
        {
            continue;
        }

        const bool duplicateId =
            std::any_of(registeredPaletteEntries_.begin(), registeredPaletteEntries_.end(),
                        [&record](const PaletteRegistration& entry) { return entry.id == record->id; });
        if (!duplicateId)
        {
            registeredPaletteEntries_.push_back(makeStoppedPaletteRegistration(*record));
        }
    }

    sortPalettes(registeredPaletteEntries_);
}

std::vector<std::string> CatalogManager::loadHomepageCuration() const
{
    std::vector<std::string> paletteIds;
    if (configManager_ == nullptr)
    {
        return paletteIds;
    }

    const std::optional<HomepagePaletteCurationDocument> curationDocument =
        configManager_->readDocumentModel<HomepagePaletteCurationDocument, HomepagePaletteCurationDocumentSpec>(
            homepageCurationDocumentKey());
    if (!curationDocument.has_value())
    {
        return paletteIds;
    }

    paletteIds = curationDocument->paletteIds;
    normalizeHomepagePaletteIds(paletteIds);
    return paletteIds;
}

bool CatalogManager::writeStoppedPaletteEntry(const PaletteRegistration& record) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    return configManager_->writeDocumentModel<PaletteRegistration, StoppedPaletteRegistrationSpec>(
        paletteDocumentKey(record.id), record);
}

bool CatalogManager::writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    const HomepagePaletteCurationDocument document{1, "palette-homepage-curation", paletteIds};

    return configManager_->writeDocumentModel<HomepagePaletteCurationDocument, HomepagePaletteCurationDocumentSpec>(
        homepageCurationDocumentKey(), document);
}

void CatalogManager::normalizeHomepagePaletteIds(std::vector<std::string>& paletteIds) const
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

bool CatalogManager::paletteIdExists(const std::string_view paletteId) const
{
    ensureStoppedPalettesLoaded();

    for (const PaletteRegistration& registeredPalette : registeredPaletteEntries_)
    {
        if (registeredPalette.id == paletteId)
        {
            return true;
        }
    }

    return false;
}

} // namespace lumalink::effects
