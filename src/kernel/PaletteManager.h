#pragma once

#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "config/PaletteConfig.h"
#include "kernel/ConfigurationManager.h"

namespace PicoLED
{

class PaletteManager
{
  public:
    explicit PaletteManager(ConfigurationManager& configurationManager);

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] const DefaultPaletteCatalogConfig& defaultCatalog() const;
    [[nodiscard]] const PaletteCatalogConfig& activeCatalog() const;
    [[nodiscard]] std::span<const PaletteDefinitionConfig> palettes() const;
    [[nodiscard]] const PaletteDefinitionConfig* findPalette(std::string_view paletteId) const;
    [[nodiscard]] const PaletteDefinitionConfig* fallbackPalette() const;
    [[nodiscard]] const PaletteDefinitionConfig& resolvePalette(std::string_view paletteId) const;
    bool replaceActiveCatalog(const PaletteCatalogConfig& catalog);
    bool upsertPalette(const PaletteDefinitionConfig& palette);
    bool removePalette(std::string_view paletteId);
    bool reorderPalettes(const std::vector<std::string>& orderedIds);

  private:
    [[nodiscard]] bool persistActiveCatalog();
    [[nodiscard]] bool rebuildState();

    ConfigurationManager& configurationManager_;
    DefaultPaletteCatalogConfig defaultCatalog_{};
    PaletteCatalogConfig activeCatalog_{};
    std::unordered_map<std::string, std::size_t> paletteIndexById_{};
    std::size_t fallbackPaletteIndex_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED