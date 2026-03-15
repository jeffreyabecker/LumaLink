#pragma once

#include <string_view>

#include "control/CommandBus.h"
#include "control/ControlCatalogProvider.h"
#include "control/ControlDispatcher.h"
#include "control/QueryBus.h"
#include "control/contracts/palette/PaletteControlContracts.h"
#include "kernel/PaletteCatalogStore.h"

namespace PicoLED
{

class PaletteControlService
{
  public:
    void bind(PaletteCatalogStore& paletteManager);

    [[nodiscard]] bool registerHandlers(CommandBus& commands, QueryBus& queries, std::string_view owner);
    [[nodiscard]] bool registerCatalog(ControlCatalogProvider& catalog, std::string_view provider);
    [[nodiscard]] bool registerDispatcher(ControlDispatcher& dispatcher, std::string_view provider);

  private:
    class PaletteCatalogQueryHandler;
    class PaletteQueryHandler;
    class UpsertPaletteCommandHandler;
    class RemovePaletteCommandHandler;
    class ReorderPalettesCommandHandler;

    PaletteCatalogStore* paletteManager_ = nullptr;
    PaletteCatalogQueryHandler* catalogQueryHandler_ = nullptr;
    PaletteQueryHandler* paletteQueryHandler_ = nullptr;
    UpsertPaletteCommandHandler* upsertCommandHandler_ = nullptr;
    RemovePaletteCommandHandler* removeCommandHandler_ = nullptr;
    ReorderPalettesCommandHandler* reorderCommandHandler_ = nullptr;
};

} // namespace PicoLED