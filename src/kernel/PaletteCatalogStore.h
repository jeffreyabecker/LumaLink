#pragma once

#include <span>
#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "render/PaletteDefinitions.h"
#include "render/RuntimePaletteTypes.h"

namespace PicoLED
{

class PaletteCatalogStore
{
  public:
    PaletteCatalogStore();
    ~PaletteCatalogStore();

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] std::span<const PaletteCatalogEntry> palettes() const;
    [[nodiscard]] const PaletteCatalogEntry* findPalette(std::string_view paletteId) const;
    [[nodiscard]] uint64_t catalogVersion() const;
    [[nodiscard]] RuntimePaletteHandle createPalette(std::string_view source) const;
    bool registerPalette(std::string id, std::string displayName,
                         std::vector<Render::EffectParameterDescriptor> parameters, RuntimePaletteFactory factory);

  private:
    [[nodiscard]] bool registerPaletteInternal(std::string id, std::string displayName,
                                               std::vector<Render::EffectParameterDescriptor> parameters,
                                               RuntimePaletteFactory factory);
    [[nodiscard]] RuntimePaletteHandle createRegisteredPalette(std::string_view paletteId) const;

    std::vector<PaletteCatalogEntry> palettes_{};
    std::unordered_map<std::string, RuntimePaletteFactory> paletteFactoryById_{};
    uint64_t catalogVersion_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED