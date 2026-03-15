#include "control/services/PaletteControlService.h"

#include <memory>

#include "render/PaletteGeneratorRegistry.h"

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
    entry.params = palette.source.params;
    return entry;
}

[[nodiscard]] PaletteControl::PaletteGeneratorParameterReadModel
toParameterReadModel(const PaletteGeneratorParameterDescriptor& parameter)
{
    PaletteControl::PaletteGeneratorParameterReadModel model;
    model.key = std::string(parameter.key);
    model.valueType = std::string(parameter.valueType);
    model.required = parameter.required;
    model.defaultValue = std::string(parameter.defaultValue);
    model.minimumValue = std::string(parameter.minimumValue);
    model.maximumValue = std::string(parameter.maximumValue);
    return model;
}

[[nodiscard]] PaletteControl::PaletteGeneratorDescriptorReadModel
toGeneratorReadModel(const PaletteGeneratorDescriptor& generator)
{
    PaletteControl::PaletteGeneratorDescriptorReadModel model;
    model.id = std::string(generator.id);
    model.displayName = std::string(generator.displayName);

    for (const PaletteGeneratorParameterDescriptor& parameter : generator.parameters)
    {
        model.parameters.push_back(toParameterReadModel(parameter));
    }

    return model;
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
    model.stateVersion = static_cast<uint32_t>(paletteManager.catalogVersion());

    if (const PaletteDefinitionConfig* fallback = findPaletteById(paletteManager, "fallback"))
    {
        model.fallbackPaletteId = fallback->id;
    }

    for (const PaletteGeneratorDescriptor& generator : paletteGeneratorDescriptors())
    {
        model.supportedGeneratorIds.push_back(std::string(generator.id));
        model.generators.push_back(toGeneratorReadModel(generator));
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
    model.stateVersion = static_cast<uint32_t>(paletteManager.catalogVersion());
    model.palette = toEntryReadModel(palette);
    return model;
}

} // namespace

class PaletteControlService::PaletteCatalogQueryHandler
    : public IQueryHandler<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>
{
  public:
    void bind(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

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
    PaletteManager* paletteManager_ = nullptr;
};

class PaletteControlService::PaletteQueryHandler
    : public IQueryHandler<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>
{
  public:
    void bind(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

    QueryResult<PaletteControl::PaletteReadModel> execute(const PaletteControl::GetPaletteQuery& query,
                                                          const QueryContext& context) override
    {
        if (paletteManager_ == nullptr || !paletteManager_->ready())
        {
            return QueryResult<PaletteControl::PaletteReadModel>::failure(
                context.correlationId, "PALETTE_QUERY_UNAVAILABLE", "Palette query handler is not initialized");
        }

        const PaletteDefinitionConfig* palette = findPaletteById(*paletteManager_, query.paletteId);
        if (palette == nullptr)
        {
            return QueryResult<PaletteControl::PaletteReadModel>::failure(context.correlationId, "PALETTE_NOT_FOUND",
                                                                          "Palette was not found");
        }

        return QueryResult<PaletteControl::PaletteReadModel>::success(buildPaletteReadModel(*paletteManager_, *palette),
                                                                      context.correlationId, "Palette snapshot");
    }

  private:
    PaletteManager* paletteManager_ = nullptr;
};

class PaletteControlService::UpsertPaletteCommandHandler : public ICommandHandler<PaletteControl::UpsertPaletteCommand>
{
  public:
    void bind(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

    CommandResult execute(const PaletteControl::UpsertPaletteCommand& command, const CommandContext& context) override
    {
        if (paletteManager_ == nullptr || !paletteManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "PALETTE_COMMAND_UNAVAILABLE",
                                          "Palette command handler is not initialized");
        }

        const uint32_t previousVersion = static_cast<uint32_t>(paletteManager_->catalogVersion());
        if (!paletteManager_->upsertPalette(command.palette))
        {
            return CommandResult::failure(context.correlationId, "PALETTE_UPSERT_FAILED",
                                          "Palette upsert was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      static_cast<uint32_t>(paletteManager_->catalogVersion()), "Palette upserted");
    }

  private:
    PaletteManager* paletteManager_ = nullptr;
};

class PaletteControlService::RemovePaletteCommandHandler : public ICommandHandler<PaletteControl::RemovePaletteCommand>
{
  public:
    void bind(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

    CommandResult execute(const PaletteControl::RemovePaletteCommand& command, const CommandContext& context) override
    {
        if (paletteManager_ == nullptr || !paletteManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "PALETTE_COMMAND_UNAVAILABLE",
                                          "Palette command handler is not initialized");
        }

        const uint32_t previousVersion = static_cast<uint32_t>(paletteManager_->catalogVersion());
        if (!paletteManager_->removePalette(command.paletteId))
        {
            return CommandResult::failure(context.correlationId, "PALETTE_REMOVE_FAILED",
                                          "Palette remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      static_cast<uint32_t>(paletteManager_->catalogVersion()), "Palette removed");
    }

  private:
    PaletteManager* paletteManager_ = nullptr;
};

class PaletteControlService::ReorderPalettesCommandHandler
    : public ICommandHandler<PaletteControl::ReorderPalettesCommand>
{
  public:
    void bind(PaletteManager* paletteManager) { paletteManager_ = paletteManager; }

    CommandResult execute(const PaletteControl::ReorderPalettesCommand& command, const CommandContext& context) override
    {
        if (paletteManager_ == nullptr || !paletteManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "PALETTE_COMMAND_UNAVAILABLE",
                                          "Palette command handler is not initialized");
        }

        const uint32_t previousVersion = static_cast<uint32_t>(paletteManager_->catalogVersion());
        if (!paletteManager_->reorderPalettes(command.orderedIds))
        {
            return CommandResult::failure(context.correlationId, "PALETTE_REORDER_FAILED",
                                          "Palette reorder was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      static_cast<uint32_t>(paletteManager_->catalogVersion()),
                                      "Palette order updated");
    }

  private:
    PaletteManager* paletteManager_ = nullptr;
};

void PaletteControlService::bind(PaletteManager& paletteManager)
{
    paletteManager_ = &paletteManager;

    static PaletteCatalogQueryHandler catalogQueryHandler;
    static PaletteQueryHandler paletteQueryHandler;
    static UpsertPaletteCommandHandler upsertCommandHandler;
    static RemovePaletteCommandHandler removeCommandHandler;
    static ReorderPalettesCommandHandler reorderCommandHandler;

    catalogQueryHandler.bind(&paletteManager);
    paletteQueryHandler.bind(&paletteManager);
    upsertCommandHandler.bind(&paletteManager);
    removeCommandHandler.bind(&paletteManager);
    reorderCommandHandler.bind(&paletteManager);

    catalogQueryHandler_ = &catalogQueryHandler;
    paletteQueryHandler_ = &paletteQueryHandler;
    upsertCommandHandler_ = &upsertCommandHandler;
    removeCommandHandler_ = &removeCommandHandler;
    reorderCommandHandler_ = &reorderCommandHandler;
}

bool PaletteControlService::registerHandlers(CommandBus& commands, QueryBus& queries, const std::string_view owner)
{
    return commands.registerHandler<PaletteControl::UpsertPaletteCommand>(owner, *upsertCommandHandler_) &&
           commands.registerHandler<PaletteControl::RemovePaletteCommand>(owner, *removeCommandHandler_) &&
           commands.registerHandler<PaletteControl::ReorderPalettesCommand>(owner, *reorderCommandHandler_) &&
           queries.registerHandler<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
               owner, *catalogQueryHandler_) &&
           queries.registerHandler<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(
               owner, *paletteQueryHandler_);
}

bool PaletteControlService::registerCatalog(ControlCatalogProvider& catalog, const std::string_view provider)
{
    return catalog.registerCommandContract<PaletteControl::UpsertPaletteCommand>(provider) &&
           catalog.registerCommandContract<PaletteControl::RemovePaletteCommand>(provider) &&
           catalog.registerCommandContract<PaletteControl::ReorderPalettesCommand>(provider) &&
           catalog
               .registerQueryContract<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
                   provider) &&
           catalog.registerQueryContract<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(provider);
}

bool PaletteControlService::registerDispatcher(ControlDispatcher& dispatcher, const std::string_view provider)
{
    return dispatcher.registerCommand<PaletteControl::UpsertPaletteCommand>(provider) &&
           dispatcher.registerCommand<PaletteControl::RemovePaletteCommand>(provider) &&
           dispatcher.registerCommand<PaletteControl::ReorderPalettesCommand>(provider) &&
           dispatcher.registerQuery<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
               provider) &&
           dispatcher.registerQuery<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(provider);
}

} // namespace PicoLED