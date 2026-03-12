#pragma once

#include "control/QueryBus.h"
#include "control/contracts/effects/EffectControlContracts.h"

namespace PicoLED
{

class EffectManager;

class EffectCatalogQueryHandler
    : public IQueryHandler<EffectControl::GetEffectCatalogQuery, EffectControl::EffectCatalogReadModel>
{
  public:
    void bind(const EffectManager& effectManager);

    QueryResult<EffectControl::EffectCatalogReadModel> execute(const EffectControl::GetEffectCatalogQuery& query,
                                                               const QueryContext& context) override;

  private:
    const EffectManager* effectManager_ = nullptr;
};

} // namespace PicoLED