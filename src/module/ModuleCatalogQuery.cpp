#include "module/ModuleCatalogQuery.h"

#include "control/CommandBus.h"
#include "module/ModuleManager.h"

namespace PicoLED
{

namespace
{

[[nodiscard]] ModuleCatalogReadModel buildModuleCatalogReadModel(const ModuleManager& moduleManager,
                                                                 const CommandBus& commandBus, const QueryBus& queryBus)
{
    ModuleCatalogReadModel model;
    model.stateVersion = moduleManager.catalogGeneration();

    for (Module* module : moduleManager.modules())
    {
        ModuleCatalogEntryReadModel entry;
        entry.name = std::string(module->name());
        entry.rank = module->rank();
        entry.enabled = module->isEnabled();
        entry.critical = module->isCritical();
        entry.status = module->isEnabled() ? "enabled" : "disabled";
        entry.commands = commandBus.registeredTypeKeysForOwner(module->name());
        entry.queries = queryBus.registeredTypeKeysForOwner(module->name());
        model.modules.push_back(std::move(entry));
    }

    return model;
}

} // namespace

void ModuleCatalogQueryHandler::bind(const ModuleManager& moduleManager, const CommandBus& commandBus,
                                     const QueryBus& queryBus)
{
    moduleManager_ = &moduleManager;
    commandBus_ = &commandBus;
    queryBus_ = &queryBus;
}

QueryResult<ModuleCatalogReadModel> ModuleCatalogQueryHandler::execute(const GetModuleCatalogQuery&,
                                                                       const QueryContext& context)
{
    if (moduleManager_ == nullptr || commandBus_ == nullptr || queryBus_ == nullptr)
    {
        return QueryResult<ModuleCatalogReadModel>::failure(context.correlationId, "MODULE_CATALOG_UNAVAILABLE",
                                                            "Module catalog query handler is not initialized");
    }

    return QueryResult<ModuleCatalogReadModel>::success(
        buildModuleCatalogReadModel(*moduleManager_, *commandBus_, *queryBus_), context.correlationId,
        "Module catalog snapshot");
}

} // namespace PicoLED