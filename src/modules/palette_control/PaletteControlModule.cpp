#include "modules/palette_control/PaletteControlModule.h"

#include <functional>
#include <memory>

#include "control/ControlCatalogProvider.h"
#include "control/CommandBus.h"
#include "control/QueryBus.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteManager.h"
#include "modules/palette_control/PaletteControlContracts.h"

namespace PicoLED
{

namespace
{

using namespace PaletteControl;

[[nodiscard]] PaletteCatalogEntryReadModel toEntryReadModel(const PaletteDefinitionConfig& palette)
{
    PaletteCatalogEntryReadModel entry;
    entry.id = palette.id;
    entry.displayName = palette.displayName;
    entry.sortOrder = palette.sortOrder;
    entry.sourceKind = paletteSourceKindName(palette.source.kind);
    entry.stops = palette.source.stops;
    entry.generatorId = palette.source.generatorId;
    entry.paramsJson = palette.source.paramsJson;
    return entry;
}

[[nodiscard]] const PaletteDefinitionConfig* findPaletteById(const PaletteManager& paletteManager,
                                                             std::string_view paletteId)
{
    for (const PaletteDefinitionConfig& palette : paletteManager.palettes())
    {
        if (palette.id == paletteId)
        {
            return &palette;
        }
    }

    return nullptr;
}

[[nodiscard]] PaletteCatalogReadModel buildCatalogReadModel(const PaletteManager& paletteManager)
{
    PaletteCatalogReadModel model;
    model.stateVersion = static_cast<uint32_t>(paletteManager.resolvedPaletteVersion());

    if (const PaletteDefinitionConfig* fallback = findPaletteById(paletteManager, "fallback"))
    {
        model.fallbackPaletteId = fallback->id;
    }

    for (const std::string& generatorId : paletteManager.supportedGeneratorIds())
    {
        model.supportedGeneratorIds.push_back(generatorId);
    }

    for (const PaletteDefinitionConfig& palette : paletteManager.palettes())
    {
        model.palettes.push_back(toEntryReadModel(palette));
    }

    return model;
}

[[nodiscard]] PaletteReadModel buildPaletteReadModel(const PaletteManager& paletteManager,
                                                     const PaletteDefinitionConfig& palette)
{
    PaletteReadModel model;
    model.stateVersion = static_cast<uint32_t>(paletteManager.resolvedPaletteVersion());
    model.palette = toEntryReadModel(palette);
    return model;
}

class PaletteCatalogQueryHandler : public IQueryHandler<GetPaletteCatalogQuery, PaletteCatalogReadModel>
{
  public:
    void setPaletteManager(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

    QueryResult<PaletteCatalogReadModel> execute(const GetPaletteCatalogQuery&, const QueryContext& context) override
    {
        if (paletteManager_ == nullptr)
        {
            return QueryResult<PaletteCatalogReadModel>::failure(context.correlationId, "PALETTE_QUERY_UNAVAILABLE",
                                                                 "Palette catalog query handler is not initialized");
        }

        return QueryResult<PaletteCatalogReadModel>::success(buildCatalogReadModel(*paletteManager_),
                                                             context.correlationId, "Palette catalog snapshot");
    }

  private:
    PaletteManager* paletteManager_ = nullptr;
};

class PaletteQueryHandler : public IQueryHandler<GetPaletteQuery, PaletteReadModel>
{
  public:
    void setPaletteManager(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

    QueryResult<PaletteReadModel> execute(const GetPaletteQuery& query, const QueryContext& context) override
    {
        if (paletteManager_ == nullptr)
        {
            return QueryResult<PaletteReadModel>::failure(context.correlationId, "PALETTE_QUERY_UNAVAILABLE",
                                                          "Palette query handler is not initialized");
        }

        const PaletteDefinitionConfig* palette = findPaletteById(*paletteManager_, query.paletteId);
        if (palette == nullptr)
        {
            return QueryResult<PaletteReadModel>::failure(context.correlationId, "PALETTE_NOT_FOUND",
                                                          "Palette was not found");
        }

        return QueryResult<PaletteReadModel>::success(buildPaletteReadModel(*paletteManager_, *palette),
                                                      context.correlationId, "Palette snapshot");
    }

  private:
    PaletteManager* paletteManager_ = nullptr;
};

class UpsertPaletteCommandHandler : public ICommandHandler<UpsertPaletteCommand>
{
  public:
    void setPaletteManager(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

    CommandResult execute(const UpsertPaletteCommand& command, const CommandContext& context) override
    {
        if (paletteManager_ == nullptr)
        {
            return CommandResult::failure(context.correlationId, "PALETTE_COMMAND_UNAVAILABLE",
                                          "Palette command handler is not initialized");
        }

        const uint32_t previousVersion = static_cast<uint32_t>(paletteManager_->resolvedPaletteVersion());
        if (!paletteManager_->upsertPalette(command.palette))
        {
            return CommandResult::failure(context.correlationId, "PALETTE_UPSERT_FAILED",
                                          "Palette upsert was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      static_cast<uint32_t>(paletteManager_->resolvedPaletteVersion()),
                                      "Palette upserted");
    }

  private:
    PaletteManager* paletteManager_ = nullptr;
};

class RemovePaletteCommandHandler : public ICommandHandler<RemovePaletteCommand>
{
  public:
    void setPaletteManager(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

    CommandResult execute(const RemovePaletteCommand& command, const CommandContext& context) override
    {
        if (paletteManager_ == nullptr)
        {
            return CommandResult::failure(context.correlationId, "PALETTE_COMMAND_UNAVAILABLE",
                                          "Palette command handler is not initialized");
        }

        const uint32_t previousVersion = static_cast<uint32_t>(paletteManager_->resolvedPaletteVersion());
        if (!paletteManager_->removePalette(command.paletteId))
        {
            return CommandResult::failure(context.correlationId, "PALETTE_REMOVE_FAILED",
                                          "Palette remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      static_cast<uint32_t>(paletteManager_->resolvedPaletteVersion()),
                                      "Palette removed");
    }

  private:
    PaletteManager* paletteManager_ = nullptr;
};

class ReorderPalettesCommandHandler : public ICommandHandler<ReorderPalettesCommand>
{
  public:
    void setPaletteManager(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

    CommandResult execute(const ReorderPalettesCommand& command, const CommandContext& context) override
    {
        if (paletteManager_ == nullptr)
        {
            return CommandResult::failure(context.correlationId, "PALETTE_COMMAND_UNAVAILABLE",
                                          "Palette command handler is not initialized");
        }

        const uint32_t previousVersion = static_cast<uint32_t>(paletteManager_->resolvedPaletteVersion());
        if (!paletteManager_->reorderPalettes(command.orderedIds))
        {
            return CommandResult::failure(context.correlationId, "PALETTE_REORDER_FAILED",
                                          "Palette reorder was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      static_cast<uint32_t>(paletteManager_->resolvedPaletteVersion()),
                                      "Palette order updated");
    }

  private:
    PaletteManager* paletteManager_ = nullptr;
};

} // namespace

class PaletteControlModule::State
{
  public:
    void bind(PaletteManager& paletteManager)
    {
        catalogQueryHandler.setPaletteManager(&paletteManager);
        paletteQueryHandler.setPaletteManager(&paletteManager);
        upsertCommandHandler.setPaletteManager(&paletteManager);
        removeCommandHandler.setPaletteManager(&paletteManager);
        reorderCommandHandler.setPaletteManager(&paletteManager);
    }

    PaletteCatalogQueryHandler catalogQueryHandler;
    PaletteQueryHandler paletteQueryHandler;
    UpsertPaletteCommandHandler upsertCommandHandler;
    RemovePaletteCommandHandler removeCommandHandler;
    ReorderPalettesCommandHandler reorderCommandHandler;
};

PaletteControlModule::PaletteControlModule()
    : Module("palette.control", 100, false, true), state_(std::make_unique<State>())
{
}

PaletteControlModule::~PaletteControlModule() = default;

bool PaletteControlModule::setup(Kernel& kernel)
{
    state_->bind(kernel.palettes());

    const bool busRegistrationOk =
        kernel.commands().registerHandler<UpsertPaletteCommand>(name(), state_->upsertCommandHandler) &&
        kernel.commands().registerHandler<RemovePaletteCommand>(name(), state_->removeCommandHandler) &&
        kernel.commands().registerHandler<ReorderPalettesCommand>(name(), state_->reorderCommandHandler) &&
        kernel.queries().registerHandler<GetPaletteCatalogQuery, PaletteCatalogReadModel>(
            name(), state_->catalogQueryHandler) &&
        kernel.queries().registerHandler<GetPaletteQuery, PaletteReadModel>(name(), state_->paletteQueryHandler);

    if (!busRegistrationOk)
    {
        return false;
    }

    return kernel.controlCatalog().registerCommandContract<UpsertPaletteCommand>(name()) &&
           kernel.controlCatalog().registerCommandContract<RemovePaletteCommand>(name()) &&
           kernel.controlCatalog().registerCommandContract<ReorderPalettesCommand>(name()) &&
           kernel.controlCatalog().registerQueryContract<GetPaletteCatalogQuery, PaletteCatalogReadModel>(name()) &&
           kernel.controlCatalog().registerQueryContract<GetPaletteQuery, PaletteReadModel>(name());
}

} // namespace PicoLED