#pragma once

#include <atomic>
#include <concepts>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "expected.hpp"
#include "util/Time.h"

namespace PicoLED
{

struct MessageContext
{
    std::string_view source{};
    uint32_t correlationId = 0;
    uint32_t timestampMs = 0;
};

struct MessageDispatchError
{
    std::string code;
    std::string message;
    uint32_t correlationId = 0;

    [[nodiscard]] static MessageDispatchError unsupported(uint32_t correlationId)
    {
        return MessageDispatchError{
            .code = "MSG_NOT_SUPPORTED",
            .message = "No handler registered for message",
            .correlationId = correlationId,
        };
    }

    [[nodiscard]] static MessageDispatchError failed(uint32_t correlationId, std::string code, std::string message)
    {
        return MessageDispatchError{
            .code = std::move(code),
            .message = std::move(message),
            .correlationId = correlationId,
        };
    }
};

template <typename TResult> using MessageDispatchResult = std::expected<TResult, std::vector<MessageDispatchError>>;

[[nodiscard]] inline uint32_t nextMessageCorrelationId()
{
    static std::atomic<uint32_t> nextId{1};
    return nextId.fetch_add(1, std::memory_order_relaxed);
}

[[nodiscard]] inline MessageContext makeMessageContext(std::string_view source,
                                                       std::optional<uint32_t> correlationId = std::nullopt,
                                                       std::optional<uint32_t> timestampMs = std::nullopt)
{
    return MessageContext{
        .source = source,
        .correlationId = correlationId.value_or(nextMessageCorrelationId()),
        .timestampMs = timestampMs.value_or(currentTimeMs()),
    };
}

[[nodiscard]] inline std::vector<MessageDispatchError>
normalizeMessageDispatchErrors(std::vector<MessageDispatchError> errors, const MessageContext& context,
                               std::string defaultCode = "MSG_DISPATCH_FAILED",
                               std::string defaultMessage = "Message dispatch failed")
{
    if (errors.empty())
    {
        errors.push_back(MessageDispatchError{
            .code = defaultCode,
            .message = defaultMessage,
            .correlationId = context.correlationId,
        });

        return errors;
    }

    for (auto& error : errors)
    {
        error.correlationId = context.correlationId;

        if (error.code.empty())
        {
            error.code = defaultCode;
        }

        if (error.message.empty())
        {
            error.message = defaultMessage;
        }
    }

    return errors;
}

[[nodiscard]] inline MessageDispatchError
normalizeMessageDispatchError(MessageDispatchError error, const MessageContext& context,
                              std::string defaultCode = "MSG_DISPATCH_FAILED",
                              std::string defaultMessage = "Message dispatch failed")
{
    error.correlationId = context.correlationId;

    if (error.code.empty())
    {
        error.code = std::move(defaultCode);
    }

    if (error.message.empty())
    {
        error.message = std::move(defaultMessage);
    }

    return error;
}
} // namespace PicoLED