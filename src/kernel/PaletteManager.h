#pragma once

#include <memory>
#include <span>
#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "ColorTypes.h"
#include "colors/palette/Palette.h"
#include "colors/palette/Sampling.h"
#include "config/PaletteConfig.h"
#include "kernel/ConfigurationManager.h"

namespace PicoLED
{

using RuntimePalette = lw::colors::palettes::Palette<Color>;
using RuntimePaletteInterface = lw::colors::palettes::IPalette<Color>;
using RuntimePaletteHandle = std::unique_ptr<RuntimePaletteInterface>;
using lw::colors::palettes::samplePalette;

class PaletteManager
{
  public:
    explicit PaletteManager(ConfigurationManager& configurationManager);
    ~PaletteManager();

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] std::span<const std::string> supportedGeneratorIds() const;
    [[nodiscard]] std::span<const PaletteDefinitionConfig> palettes() const;
    [[nodiscard]] uint64_t paletteDefinitionVersion() const;
    [[nodiscard]] uint64_t resolvedPaletteVersion() const;
    [[nodiscard]] RuntimePaletteHandle resolvePalette(std::string_view paletteId) const;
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