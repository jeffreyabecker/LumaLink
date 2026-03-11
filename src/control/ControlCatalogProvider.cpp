#include "control/ControlCatalogProvider.h"

#include <algorithm>
#include <utility>

namespace PicoLED
{

namespace
{

[[nodiscard]] bool controlContractDescriptorLess(const ControlContractDescriptor& left,
                                                 const ControlContractDescriptor& right)
{
    if (left.id == right.id)
    {
        return left.provider < right.provider;
    }

    return left.id < right.id;
}

} // namespace

bool ControlCatalogProvider::registerContract(ControlContractDescriptor descriptor)
{
    if (descriptor.id.empty() || hasContract(descriptor.id))
    {
        return false;
    }

    contracts_.push_back(std::move(descriptor));
    std::sort(contracts_.begin(), contracts_.end(), controlContractDescriptorLess);
    catalogGeneration_ += 1;
    return true;
}

bool ControlCatalogProvider::hasContract(const std::string_view id) const
{
    for (const ControlContractDescriptor& descriptor : contracts_)
    {
        if (descriptor.id == id)
        {
            return true;
        }
    }

    return false;
}

std::vector<ControlContractDescriptor> ControlCatalogProvider::contracts() const
{
    return contracts_;
}

ControlCatalogReadModel ControlCatalogProvider::snapshot(const uint32_t stateVersion) const
{
    ControlCatalogReadModel model;
    model.stateVersion = stateVersion == 0 ? catalogGeneration_ : stateVersion;
    model.catalogGeneration = catalogGeneration_;
    model.contracts = contracts_;
    return model;
}

uint32_t ControlCatalogProvider::catalogGeneration() const
{
    return catalogGeneration_;
}

bool ControlCatalogProvider::unregisterProvider(const std::string_view provider)
{
    const auto originalSize = contracts_.size();
    contracts_.erase(std::remove_if(contracts_.begin(), contracts_.end(),
                                    [provider](const ControlContractDescriptor& descriptor)
                                    { return descriptor.provider == provider; }),
                     contracts_.end());

    if (contracts_.size() == originalSize)
    {
        return false;
    }

    catalogGeneration_ += 1;
    return true;
}

void ControlCatalogQueryHandler::bind(const ControlCatalogProvider& provider)
{
    provider_ = &provider;
}

QueryResult<ControlCatalogReadModel> ControlCatalogQueryHandler::execute(const GetControlCatalogQuery&,
                                                                         const QueryContext& context)
{
    if (provider_ == nullptr)
    {
        return QueryResult<ControlCatalogReadModel>::failure(context.correlationId, "CONTROL_CATALOG_UNAVAILABLE",
                                                             "Control catalog query handler is not initialized");
    }

    return QueryResult<ControlCatalogReadModel>::success(provider_->snapshot(), context.correlationId,
                                                         "Control catalog snapshot");
}

} // namespace PicoLED