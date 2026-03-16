#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "control/ControlCatalogProvider.h"
#include "control/support/ControlSupport.h"

namespace PicoLED
{

class CommandBus;
class QueryBus;

class ControlDispatcher
{
  public:
    using ControlContext = CommandContext;

    void bind(CommandBus& commands, QueryBus& queries, const ControlCatalogProvider& catalog);

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] bool registerCommand(std::string_view provider)
    {
        if (commands_ == nullptr || catalog_ == nullptr)
        {
            return false;
        }

        const std::string id(busTypeKey<TCommand>());
        if (findRegistration(ControlContractKind::Command, id) != nullptr)
        {
            return false;
        }

        registrations_.push_back(Registration{
            .id = id,
            .kind = ControlContractKind::Command,
            .provider = std::string(provider),
            .invoker = [this](const ControlRequestEnvelope& request, const ControlContext& context)
            { return dispatchCommand<TCommand>(request, context); },
        });
        return true;
    }

    template <typename TQuery, typename TResponse>
        requires IsCommandContract<TQuery> && IsQueryResponseContract<TResponse>
    [[nodiscard]] bool registerQuery(std::string_view provider)
    {
        if (queries_ == nullptr || catalog_ == nullptr)
        {
            return false;
        }

        const std::string id(busTypeKey<TQuery>());
        if (findRegistration(ControlContractKind::Query, id) != nullptr)
        {
            return false;
        }

        registrations_.push_back(Registration{
            .id = id,
            .kind = ControlContractKind::Query,
            .provider = std::string(provider),
            .invoker = [this](const ControlRequestEnvelope& request, const ControlContext& context)
            { return dispatchQuery<TQuery, TResponse>(request, context); },
        });
        return true;
    }

    [[nodiscard]] ControlResponseEnvelope dispatch(const ControlRequestEnvelope& request,
                                                   const ControlContext& context) const;
    [[nodiscard]] bool hasRegistration(ControlContractKind kind, std::string_view id) const;
    [[nodiscard]] bool unregisterProvider(std::string_view provider);

  private:
    using Invoker = std::function<ControlResponseEnvelope(const ControlRequestEnvelope&, const ControlContext&)>;

    struct Registration
    {
        std::string id;
        ControlContractKind kind = ControlContractKind::Command;
        std::string provider;
        Invoker invoker;
    };

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] ControlResponseEnvelope dispatchCommand(const ControlRequestEnvelope& request,
                                                          const ControlContext& context) const
    {
        const auto decodeResult = decodeControlPayload<TCommand>(request);
        if (!decodeResult.payload.has_value())
        {
            return makeErrorResponseEnvelope(
                request.correlationId,
                decodeResult.code.empty() ? std::string("CTL_PAYLOAD_INVALID") : decodeResult.code,
                decodeResult.message.empty() ? std::string("Request payload is invalid") : decodeResult.message,
                catalogGeneration());
        }

        const auto result = commands_->executeDetailed(*decodeResult.payload, context);
        return makeDetailedCommandResponseEnvelope(result, request.correlationId, catalogGeneration());
    }

    template <typename TQuery, typename TResponse>
        requires IsCommandContract<TQuery> && IsQueryResponseContract<TResponse>
    [[nodiscard]] ControlResponseEnvelope dispatchQuery(const ControlRequestEnvelope& request,
                                                        const ControlContext& context) const
    {
        const auto decodeResult = decodeControlPayload<TQuery>(request);
        if (!decodeResult.payload.has_value())
        {
            return makeErrorResponseEnvelope(
                request.correlationId,
                decodeResult.code.empty() ? std::string("CTL_PAYLOAD_INVALID") : decodeResult.code,
                decodeResult.message.empty() ? std::string("Request payload is invalid") : decodeResult.message,
                catalogGeneration());
        }

        const auto result = queries_->execute<TQuery, TResponse>(*decodeResult.payload, context);
        return makeQueryResponseEnvelope(result, catalogGeneration());
    }

    [[nodiscard]] const Registration* findRegistration(ControlContractKind kind, std::string_view id) const;
    [[nodiscard]] Registration* findRegistration(ControlContractKind kind, std::string_view id);
    [[nodiscard]] std::optional<uint32_t> catalogGeneration() const;

    CommandBus* commands_ = nullptr;
    QueryBus* queries_ = nullptr;
    const ControlCatalogProvider* catalog_ = nullptr;
    std::vector<Registration> registrations_;
};

} // namespace PicoLED