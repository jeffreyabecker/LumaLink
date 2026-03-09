#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "control/CommandBus.h"

namespace PicoLED
{

using QueryContext = CommandContext;

template <typename TResponse>
struct QueryResult
{
    bool ok = false;
    std::string code;
    std::string message;
    uint32_t correlationId = 0;
    std::optional<TResponse> response;

    static QueryResult success(TResponse response,
                               uint32_t correlationId,
                               std::string message = "Query executed")
    {
        return QueryResult{
            .ok = true,
            .code = "QRY_OK",
            .message = std::move(message),
            .correlationId = correlationId,
            .response = std::move(response),
        };
    }

    static QueryResult failure(uint32_t correlationId,
                               std::string code,
                               std::string message)
    {
        return QueryResult{
            .ok = false,
            .code = std::move(code),
            .message = std::move(message),
            .correlationId = correlationId,
            .response = std::nullopt,
        };
    }
};

class IQueryHandlerBase
{
public:
    virtual ~IQueryHandlerBase() = default;
};

template <IsJsonSerializable TQuery, typename TResponse>
class IQueryHandler : public IQueryHandlerBase
{
public:
    virtual QueryResult<TResponse> execute(const TQuery& query, const QueryContext& context) = 0;
};

template <IsJsonSerializable TQuery, typename TResponse>
class SimpleQueryHandler : public IQueryHandler<TQuery, std::reference_wrapper<const TResponse>>
{
public:
    explicit SimpleQueryHandler(const TResponse& value)
        : value_(value)
    {
    }

    QueryResult<std::reference_wrapper<const TResponse>> execute(const TQuery& query, const QueryContext& context) override
    {
        (void)query;
        return QueryResult<std::reference_wrapper<const TResponse>>::success(std::cref(value_),
                                                                             context.correlationId);
    }

private:
    const TResponse& value_;
};

class QueryBus
{
public:
    template <IsJsonSerializable TQuery, typename TResponse>
    [[nodiscard]] bool registerHandler(std::string_view owner, IQueryHandler<TQuery, TResponse>& handler)
    {
        const void* typeKey = queryTypeKey<TQuery, TResponse>();
        if (findRegistration(typeKey) != nullptr)
        {
            return false;
        }

        handlers_.push_back(QueryRegistration{
            .typeKey = typeKey,
            .owner = owner,
            .handler = &handler,
        });
        return true;
    }

    template <IsJsonSerializable TQuery, typename TResponse>
    [[nodiscard]] bool hasHandler() const
    {
        return findRegistration(queryTypeKey<TQuery, TResponse>()) != nullptr;
    }

    template <IsJsonSerializable TQuery, typename TResponse>
    [[nodiscard]] QueryResult<TResponse> execute(const TQuery& query, const QueryContext& context) const
    {
        const QueryRegistration* registration = findRegistration(queryTypeKey<TQuery, TResponse>());
        if (registration == nullptr)
        {
            return QueryResult<TResponse>::failure(context.correlationId,
                                                  "QRY_NOT_SUPPORTED",
                                                  "No handler registered for query");
        }

        auto* handler = static_cast<IQueryHandler<TQuery, TResponse>*>(registration->handler);
        QueryResult<TResponse> result = handler->execute(query, context);
        result.correlationId = context.correlationId;

        if (result.ok && result.code.empty())
        {
            result.code = "QRY_OK";
        }

        if (result.ok && result.message.empty())
        {
            result.message = "Query executed";
        }

        return result;
    }

    void unregisterOwner(std::string_view owner)
    {
        handlers_.erase(std::remove_if(handlers_.begin(),
                                       handlers_.end(),
                                       [owner](const QueryRegistration& registration)
                                       {
                                           return registration.owner == owner;
                                       }),
                        handlers_.end());
    }

    [[nodiscard]] std::size_t handlerCount() const
    {
        return handlers_.size();
    }

private:
    template <IsJsonSerializable TQuery, typename TResponse>
    static const void* queryTypeKey()
    {
        static constexpr int TypeToken = 0;
        return &TypeToken;
    }

    struct QueryRegistration
    {
        const void* typeKey = nullptr;
        std::string_view owner;
        IQueryHandlerBase* handler = nullptr;
    };

    [[nodiscard]] QueryRegistration* findRegistration(const void* typeKey)
    {
        for (QueryRegistration& registration : handlers_)
        {
            if (registration.typeKey == typeKey)
            {
                return &registration;
            }
        }

        return nullptr;
    }

    [[nodiscard]] const QueryRegistration* findRegistration(const void* typeKey) const
    {
        for (const QueryRegistration& registration : handlers_)
        {
            if (registration.typeKey == typeKey)
            {
                return &registration;
            }
        }

        return nullptr;
    }

    std::vector<QueryRegistration> handlers_;
};

} // namespace PicoLED