#pragma once

#include "control/QueryBus.h"
#include "module/ModuleCatalogContracts.h"

namespace PicoLED
{

class CommandBus;
class ModuleManager;

class ModuleCatalogQueryHandler : public IQueryHandler<GetModuleCatalogQuery, ModuleCatalogReadModel>
{
  public:
    void bind(const ModuleManager& moduleManager, const CommandBus& commandBus, const QueryBus& queryBus);

    QueryResult<ModuleCatalogReadModel> execute(const GetModuleCatalogQuery& query,
                                                const QueryContext& context) override;

  private:
    const ModuleManager* moduleManager_ = nullptr;
    const CommandBus* commandBus_ = nullptr;
    const QueryBus* queryBus_ = nullptr;
};

} // namespace PicoLED