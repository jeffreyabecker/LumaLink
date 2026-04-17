#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <LumaLinkJson.h>

#include "ConfigurationManager.h"
#include "ICreateRenderingResources.h"
#include "EffectRegistration.h"
#include "PaletteRegistration.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink
{

/**
 * @brief CatalogManager consolidates effect registration and palette catalog management.
 *
 * This class inherits from DefaultRenderingResourcesProvider to provide:
 * - Effect registration and creation (from EffectManager)
 * - Palette catalog store and creation (from PaletteCatalogStore)
 * - Output type registration (inherited from DefaultRenderingResourcesProvider)
 */
class CatalogManager : public DefaultRenderingResourcesProvider
{
  public:
    CatalogManager();
    explicit CatalogManager(ConfigurationManager& configManager);
    ~CatalogManager() override;

    // Effect Manager interface
    bool registerEffect(render::EffectRegistration registration);
    const render::EffectRegistration* findEffect(std::string_view effectId) const;
    std::span<const render::EffectRegistration> effects() const;

    // Palette Catalog Store interface
    std::vector<PaletteCatalogEntry> palettes() const;
    std::optional<PaletteCatalogEntry> findPalette(std::string_view paletteId) const;
    std::vector<std::string> homepagePaletteIds() const;
    bool registerPalette(std::string id, std::string displayName, JsonDocument parameterSchema,
                         RuntimePaletteFactory factory,
                         render::ParameterValidationCallback validateParameters = render::makeObjectParameterValidator());
    bool upsertPalette(std::string id, std::string displayName, std::string stops);
    bool removePalette(std::string_view paletteId);
    bool setHomepagePaletteIds(std::vector<std::string> paletteIds);

    // ICreateRenderingResources overrides (from DefaultRenderingResourcesProvider parent)
    // These forward to the respective managers:
    render::BaseEffectPtr createEffect(std::string_view effectId) const override;
    RuntimePaletteHandle createPalette(std::string_view source) const override;

  private:
    struct PaletteRecord
    {
        PaletteCatalogEntry entry;
        render::ParameterValidationCallback validateParameters = render::makeObjectParameterValidator();
        RuntimePaletteFactory factory;
    };

    void ensureStoppedPalettesLoaded() const;
    std::vector<std::string> loadHomepageCuration() const;
    bool writeStoppedPaletteEntry(const PaletteCatalogEntry& record) const;
    bool writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const;
    void normalizeHomepagePaletteIds(std::vector<std::string>& paletteIds) const;
    bool paletteIdExists(std::string_view paletteId) const;

    // Effect manager state
    std::vector<render::EffectRegistration> registrations_{};

    // Palette catalog store state
    ConfigurationManager* configManager_ = nullptr;
    mutable bool stoppedPalettesLoaded_ = false;
    mutable std::vector<PaletteRecord> registeredPaletteEntries_{};
};

} // namespace lumalink
