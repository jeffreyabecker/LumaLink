#include "kernel/EffectCatalogQuery.h"

#include "kernel/EffectManager.h"

namespace PicoLED
{

namespace
{

[[nodiscard]] EffectControl::EffectCatalogReadModel buildEffectCatalogReadModel(const EffectManager& effectManager)
{
    EffectControl::EffectCatalogReadModel model;
    model.stateVersion = effectManager.catalogVersion();
    model.catalogVersion = effectManager.catalogVersion();

    for (const Render::EffectRegistration& registration : effectManager.registrations())
    {
        EffectControl::EffectCatalogEntryReadModel entry;
        entry.id = registration.id;
        entry.displayName = registration.displayName;
        entry.sourceModule = registration.sourceModule;
        entry.description = registration.description;
        entry.tags = registration.tags;
        entry.palette = registration.palette;
        entry.parameters = registration.parameters;
        model.effects.push_back(std::move(entry));
    }

    return model;
}

} // namespace

void EffectCatalogQueryHandler::bind(const EffectManager& effectManager)
{
    effectManager_ = &effectManager;
}

QueryResult<EffectControl::EffectCatalogReadModel>
EffectCatalogQueryHandler::execute(const EffectControl::GetEffectCatalogQuery&, const QueryContext& context)
{
    if (effectManager_ == nullptr)
    {
        return QueryResult<EffectControl::EffectCatalogReadModel>::failure(
            context.correlationId, "EFFECT_CATALOG_UNAVAILABLE", "Effect catalog query handler is not initialized");
    }

    return QueryResult<EffectControl::EffectCatalogReadModel>::success(
        buildEffectCatalogReadModel(*effectManager_), context.correlationId, "Effect catalog snapshot");
}

} // namespace PicoLED