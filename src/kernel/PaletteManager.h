#pragma once

#include <memory>
#include <span>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "config/PaletteConfig.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/PaletteRuntime.h"

namespace PicoLED
{

class PaletteManager
{
  public:
    explicit PaletteManager(ConfigurationManager& configurationManager);
    ~PaletteManager();

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] const DefaultPaletteCatalogConfig& defaultCatalog() const;
    [[nodiscard]] const PaletteCatalogConfig& activeCatalog() const;
    [[nodiscard]] std::span<const std::string> supportedGeneratorIds() const;
    [[nodiscard]] std::span<const PaletteDefinitionConfig> palettes() const;
    [[nodiscard]] std::span<const ResolvedPalette> resolvedPalettes() const;
    [[nodiscard]] uint64_t paletteDefinitionVersion() const;
    [[nodiscard]] uint64_t resolvedPaletteVersion() const;
    [[nodiscard]] const PaletteDefinitionConfig* findPalette(std::string_view paletteId) const;
    [[nodiscard]] const ResolvedPalette* findResolvedPalette(std::string_view paletteId) const;
    [[nodiscard]] const PaletteDefinitionConfig* fallbackPalette() const;
    [[nodiscard]] const PaletteDefinitionConfig& resolvePaletteDefinition(std::string_view paletteId) const;
    [[nodiscard]] RuntimePaletteHandle resolvePalette(std::string_view paletteId) const;
    [[nodiscard]] const ResolvedPalette& resolveResolvedPalette(std::string_view paletteId) const;
    bool refreshGeneratedPalettes(uint8_t stepOverride = 0);
    bool replaceActiveCatalog(const PaletteCatalogConfig& catalog);
    bool upsertPalette(const PaletteDefinitionConfig& palette);
    bool removePalette(std::string_view paletteId);
    bool reorderPalettes(const std::vector<std::string>& orderedIds);

  private:
    [[nodiscard]] bool persistActiveCatalog();
    [[nodiscard]] bool rebuildState(bool allowPartial, bool* catalogChanged = nullptr);

    struct RuntimeState;

    ConfigurationManager& configurationManager_;
    DefaultPaletteCatalogConfig defaultCatalog_{};
    PaletteCatalogConfig activeCatalog_{};
    std::unordered_map<std::string, std::size_t> paletteIndexById_{};
    std::size_t fallbackPaletteIndex_ = 0;
    std::unique_ptr<RuntimeState> runtimeState_{};
    bool initialized_ = false;
};

} // namespace PicoLED