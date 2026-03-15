#include "control/services/PaletteControlService.h"

namespace PicoLED
{

namespace
{

using namespace PaletteControl;

[[nodiscard]] PaletteCatalogEntryReadModel toEntryReadModel(const PaletteCatalogEntry& palette)
{
    PaletteCatalogEntryReadModel entry;
    entry.id = palette.id;
    entry.displayName = palette.displayName;
    return entry;
}

[[nodiscard]] const PaletteCatalogEntry* findPaletteById(const PaletteCatalogStore& paletteManager,
                                                         std::string_view paletteId)
{
    for (const PaletteCatalogEntry& palette : paletteManager.palettes())
    {
        if (palette.id == paletteId)
        {
            return &palette;
        }
    }

    return nullptr;
}

[[nodiscard]] PaletteCatalogReadModel buildCatalogReadModel(const PaletteCatalogStore& paletteManager)
{
    PaletteCatalogReadModel model;
    model.stateVersion = static_cast<uint32_t>(paletteManager.catalogVersion());

    for (const PaletteCatalogEntry& palette : paletteManager.palettes())
    {
        model.palettes.push_back(toEntryReadModel(palette));
    }

    return model;
}

[[nodiscard]] PaletteReadModel buildPaletteReadModel(const PaletteCatalogStore& paletteManager,
                                                     const PaletteCatalogEntry& palette)
{
    PaletteReadModel model;
    model.stateVersion = static_cast<uint32_t>(paletteManager.catalogVersion());
    model.palette = toEntryReadModel(palette);
    return model;
}

} // namespace

class PaletteControlService::PaletteCatalogQueryHandler
    : public IQueryHandler<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>
{
  public:
    void bind(PaletteCatalogStore* paletteManager) { paletteManager_ = paletteManager; }

    QueryResult<PaletteControl::PaletteCatalogReadModel> execute(const PaletteControl::GetPaletteCatalogQuery&,
                                                                 const QueryContext& context) override
    {
        if (paletteManager_ == nullptr || !paletteManager_->ready())
        {
            return QueryResult<PaletteControl::PaletteCatalogReadModel>::failure(
                context.correlationId, "PALETTE_QUERY_UNAVAILABLE", "Palette catalog query handler is not initialized");
        }

        return QueryResult<PaletteControl::PaletteCatalogReadModel>::success(
            buildCatalogReadModel(*paletteManager_), context.correlationId, "Palette catalog snapshot");
    }

  private:
    PaletteCatalogStore* paletteManager_ = nullptr;
};

class PaletteControlService::PaletteQueryHandler
    : public IQueryHandler<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>
{
  public:
    void bind(PaletteCatalogStore* paletteManager) { paletteManager_ = paletteManager; }

    QueryResult<PaletteControl::PaletteReadModel> execute(const PaletteControl::GetPaletteQuery& query,
                                                          const QueryContext& context) override
    {
        if (paletteManager_ == nullptr || !paletteManager_->ready())
        {
            return QueryResult<PaletteControl::PaletteReadModel>::failure(
                context.correlationId, "PALETTE_QUERY_UNAVAILABLE", "Palette query handler is not initialized");
        }

        const PaletteCatalogEntry* palette = findPaletteById(*paletteManager_, query.paletteId);
        if (palette == nullptr)
        {
            return QueryResult<PaletteControl::PaletteReadModel>::failure(context.correlationId, "PALETTE_NOT_FOUND",
                                                                          "Palette was not found");
        }

        return QueryResult<PaletteControl::PaletteReadModel>::success(buildPaletteReadModel(*paletteManager_, *palette),
                                                                      context.correlationId, "Palette snapshot");
    }

  private:
    PaletteCatalogStore* paletteManager_ = nullptr;
};

void PaletteControlService::bind(PaletteCatalogStore& paletteManager)
{
    paletteManager_ = &paletteManager;

    static PaletteCatalogQueryHandler catalogQueryHandler;
    static PaletteQueryHandler paletteQueryHandler;

    catalogQueryHandler.bind(&paletteManager);
    paletteQueryHandler.bind(&paletteManager);

    catalogQueryHandler_ = &catalogQueryHandler;
    paletteQueryHandler_ = &paletteQueryHandler;
}

bool PaletteControlService::registerHandlers(CommandBus& commands, QueryBus& queries, const std::string_view owner)
{
    (void)commands;
    return queries.registerHandler<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
               owner, *catalogQueryHandler_) &&
           queries.registerHandler<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(
               owner, *paletteQueryHandler_);
}

bool PaletteControlService::registerCatalog(ControlCatalogProvider& catalog, const std::string_view provider)
{
    return catalog
               .registerQueryContract<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
                   provider) &&
           catalog.registerQueryContract<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(provider);
}

bool PaletteControlService::registerDispatcher(ControlDispatcher& dispatcher, const std::string_view provider)
{
    return dispatcher.registerQuery<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
               provider) &&
           dispatcher.registerQuery<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(provider);
}

} // namespace PicoLED