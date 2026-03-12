#pragma once

#include <span>
#include <cstdint>
#include <cstddef>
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
    ~PaletteManager();

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] std::span<const std::string> supportedGeneratorIds() const;
    [[nodiscard]] std::span<const PaletteDefinitionConfig> palettes() const;
    [[nodiscard]] uint64_t catalogVersion() const;
    bool replaceActiveCatalog(const PaletteCatalogConfig& catalog);
    bool upsertPalette(const PaletteDefinitionConfig& palette);
    bool removePalette(std::string_view paletteId);
    bool reorderPalettes(const std::vector<std::string>& orderedIds);

  private:
    [[nodiscard]] bool persistActiveCatalog();
    [[nodiscard]] bool rebuildState(bool allowPartial, bool* catalogChanged = nullptr);

    ConfigurationManager& configurationManager_;
    DefaultPaletteCatalogConfig defaultCatalog_{};
    PaletteCatalogConfig activeCatalog_{};
    std::unordered_map<std::string, std::size_t> paletteIndexById_{};
    uint64_t catalogVersion_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED