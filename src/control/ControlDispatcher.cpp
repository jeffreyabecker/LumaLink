#include "control/ControlDispatcher.h"

#include <algorithm>

#include "control/CommandBus.h"
#include "control/QueryBus.h"

namespace PicoLED
{

void ControlDispatcher::bind(CommandBus& commands, QueryBus& queries, const ControlCatalogProvider& catalog)
{
    commands_ = &commands;
    queries_ = &queries;
    catalog_ = &catalog;
}

ControlResponseEnvelope ControlDispatcher::dispatch(const ControlRequestEnvelope& request,
                                                    const ControlContext& context) const
{
    const Registration* registration = findRegistration(request.kind, request.id);
    if (registration == nullptr)
    {
        return makeErrorResponseEnvelope(request.correlationId, "CTL_NOT_SUPPORTED",
                                         "No control mapping exists for request id", catalogGeneration());
    }

    return registration->invoker(request, context);
}

bool ControlDispatcher::hasRegistration(const ControlContractKind kind, const std::string_view id) const
{
    return findRegistration(kind, id) != nullptr;
}

bool ControlDispatcher::unregisterProvider(const std::string_view provider)
{
    const auto initialSize = registrations_.size();
    registrations_.erase(std::remove_if(registrations_.begin(), registrations_.end(),
                                        [provider](const Registration& registration)
                                        { return registration.provider == provider; }),
                         registrations_.end());
    return registrations_.size() != initialSize;
}

const ControlDispatcher::Registration* ControlDispatcher::findRegistration(const ControlContractKind kind,
                                                                           const std::string_view id) const
{
    for (const Registration& registration : registrations_)
    {
        if (registration.kind == kind && registration.id == id)
        {
            return &registration;
        }
    }

    return nullptr;
}

ControlDispatcher::Registration* ControlDispatcher::findRegistration(const ControlContractKind kind,
                                                                     const std::string_view id)
{
    for (Registration& registration : registrations_)
    {
        if (registration.kind == kind && registration.id == id)
        {
            return &registration;
        }
    }

    return nullptr;
}

std::optional<uint32_t> ControlDispatcher::catalogGeneration() const
{
    if (catalog_ == nullptr)
    {
        return std::nullopt;
    }

    return catalog_->catalogGeneration();
}

} // namespace PicoLED