#pragma once

#include <span>
#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "control/ControlCatalogProvider.h"
#include "control/ControlDispatcher.h"
#include "control/QueryBus.h"
#include "control/contracts/palette/PaletteControlContracts.h"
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
    [[nodiscard]] bool registerControlHandlers(CommandBus& commands, QueryBus& queries, std::string_view owner);
    [[nodiscard]] bool registerControlCatalog(ControlCatalogProvider& catalog, std::string_view provider) const;
    [[nodiscard]] bool registerControlDispatcher(ControlDispatcher& dispatcher, std::string_view provider) const;

  private:
    class PaletteCatalogQueryHandler;
    class PaletteQueryHandler;

    void bindControlHandlers();

    [[nodiscard]] bool registerPaletteInternal(std::string id, std::string displayName,
                           std::vector<Render::EffectParameterDescriptor> parameters,
                           RuntimePaletteFactory factory);
    [[nodiscard]] RuntimePaletteHandle createRegisteredPalette(std::string_view paletteId) const;

    std::vector<PaletteCatalogEntry> palettes_{};
    std::unordered_map<std::string, RuntimePaletteFactory> paletteFactoryById_{};
    PaletteCatalogQueryHandler* catalogQueryHandler_ = nullptr;
    PaletteQueryHandler* paletteQueryHandler_ = nullptr;
    uint64_t catalogVersion_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED