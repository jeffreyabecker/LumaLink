#pragma once

#include <atomic>
#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "expected.hpp"
#include "util/Time.h"

namespace PicoLED
{

template <typename TMessage>
concept HasMessageId = requires {
    { TMessage::MessageId } -> std::convertible_to<std::string_view>;
};

template <typename TMessage>
concept HasMessageResult = requires { typename TMessage::Result; };

template <typename TMessage>
concept IsMessageContract = HasMessageId<TMessage> && HasMessageResult<TMessage>;

template <typename TMessage>
    requires HasMessageId<TMessage>
[[nodiscard]] constexpr std::string_view messageId()
{
    return std::string_view(TMessage::MessageId);
}

enum class MessageSource : uint8_t
{
    Http,
    Serial,
    Ddp,
    Module,
};

struct MessageContext
{
    MessageSource source = MessageSource::Module;
    uint32_t correlationId = 0;
    uint32_t timestampMs = 0;
    std::string actor;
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

template <typename TResult> using MessageDispatchResult = std::expected<TResult, MessageDispatchError>;

template <typename TResult>
struct NormalizedMessageResult
{
    bool ok = true;
    std::string code;
    std::string message;
    uint32_t correlationId = 0;
    TResult payload;
};

[[nodiscard]] inline uint32_t nextMessageCorrelationId()
{
    static std::atomic<uint32_t> nextId{1};
    return nextId.fetch_add(1, std::memory_order_relaxed);
}

[[nodiscard]] inline MessageContext makeMessageContext(MessageSource source, std::string actor)
{
    return MessageContext{
        .source = source,
        .correlationId = nextMessageCorrelationId(),
        .timestampMs = currentTimeMs(),
        .actor = std::move(actor),
    };
}

[[nodiscard]] inline MessageDispatchError normalizeMessageDispatchError(MessageDispatchError error,
                                                                       const MessageContext& context,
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

template <typename TResult>
[[nodiscard]] NormalizedMessageResult<TResult> normalizeMessageSuccess(TResult payload,
                                                                       const MessageContext& context,
                                                                       std::string code = "MSG_OK",
                                                                       std::string message = "Message handled")
{
    return NormalizedMessageResult<TResult>{
        .ok = true,
        .code = std::move(code),
        .message = std::move(message),
        .correlationId = context.correlationId,
        .payload = std::move(payload),
    };
}

} // namespace PicoLED