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
#include "CatalogTypes.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink::effects
{

/**
 * @brief CatalogManager consolidates effect registration and palette catalog management.
 *
 * This class inherits from DefaultRenderingResourcesProvider to provide:
 * - Effect registration and creation (from EffectManager)
 * - Palette catalog registration, queries, and runtime creation
 * - Output type registration (inherited from DefaultRenderingResourcesProvider)
 */
class CatalogManager : public lumalink::DefaultRenderingResourcesProvider
{
  public:
    CatalogManager();
    explicit CatalogManager(ConfigurationManager& configManager);
    ~CatalogManager() override;

    // Effect Manager interface
    bool registerEffect(EffectRegistration registration);
    const EffectRegistration* findEffect(std::string_view effectId) const;
    std::span<const EffectRegistration> effects() const;

    // Palette catalog interface
    std::vector<PaletteRegistration> palettes() const;
    std::optional<PaletteRegistration> findPalette(std::string_view paletteId) const;
    std::vector<std::string> homepagePaletteIds() const;
    bool registerPalette(std::string id, std::string displayName, JsonDocument parameterSchema,
                         RuntimePaletteFactory factory,
                         ParameterValidationCallback validateParameters = makeObjectParameterValidator());
    bool upsertPalette(std::string id, std::string displayName, std::string stops);
    bool removePalette(std::string_view paletteId);
    bool setHomepagePaletteIds(std::vector<std::string> paletteIds);

    // ICreateRenderingResources overrides (from DefaultRenderingResourcesProvider parent)
    // These forward to the respective managers:
    lumalink::render::BaseEffectPtr createEffect(std::string_view effectId) const override;
    RuntimePaletteHandle createPalette(std::string_view source) const override;

  private:
    void ensureStoppedPalettesLoaded() const;
    std::vector<std::string> loadHomepageCuration() const;
    bool writeStoppedPaletteEntry(const PaletteRegistration& record) const;
    bool writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const;
    void normalizeHomepagePaletteIds(std::vector<std::string>& paletteIds) const;
    bool paletteIdExists(std::string_view paletteId) const;

    // Effect manager state
    std::vector<EffectRegistration> registrations_{};

    // Palette catalog store state
    ConfigurationManager* configManager_ = nullptr;
    mutable bool stoppedPalettesLoaded_ = false;
    mutable std::vector<PaletteRegistration> registeredPaletteEntries_{};
};

} // namespace lumalink::effects
