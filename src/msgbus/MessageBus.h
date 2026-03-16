#pragma once

#include <atomic>
#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>

#include "msgbus/OwnedMessageRegistry.h"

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

class IMessageHandlerBase
{
  public:
    virtual ~IMessageHandlerBase() = default;
};

template <typename TMessage>
    requires IsMessageContract<TMessage>
class IMessageHandler : public IMessageHandlerBase
{
  public:
    using Result = typename TMessage::Result;

    virtual MessageDispatchResult<Result> handle(const TMessage& message, const MessageContext& context) = 0;
};

class MessageBus
{
  public:
    template <typename TMessage>
        requires IsMessageContract<TMessage>
    [[nodiscard]] bool registerHandler(std::string_view owner, IMessageHandler<TMessage>& handler)
    {
        return registry_.registerHandler(messageId<TMessage>(), owner, handler);
    }

    template <typename TMessage>
        requires IsMessageContract<TMessage>
    [[nodiscard]] bool hasHandler() const
    {
        return registry_.find(messageId<TMessage>()) != nullptr;
    }

    template <typename TMessage>
        requires IsMessageContract<TMessage>
    [[nodiscard]] MessageDispatchResult<typename TMessage::Result> dispatch(const TMessage& message,
                                                                            const MessageContext& context) const
    {
        auto* handler = static_cast<IMessageHandler<TMessage>*>(registry_.find(messageId<TMessage>()));
        if (handler == nullptr)
        {
            return std::unexpected(MessageDispatchError::unsupported(context.correlationId));
        }

        MessageDispatchResult<typename TMessage::Result> result = handler->handle(message, context);
        if (result.has_value())
        {
            return result;
        }

        MessageDispatchError error = result.error();
        error.correlationId = context.correlationId;

        if (error.code.empty())
        {
            error.code = "MSG_DISPATCH_FAILED";
        }

        if (error.message.empty())
        {
            error.message = "Message dispatch failed";
        }

        return std::unexpected(std::move(error));
    }

    template <typename TMessage>
        requires IsMessageContract<TMessage>
    [[nodiscard]] MessageDispatchResult<typename TMessage::Result>
    dispatch(const TMessage& message, MessageSource source, std::string actor) const
    {
        return dispatch(message, MessageContext{
                                     .source = source,
                                     .correlationId = nextCorrelationId(),
                                     .timestampMs = currentTimeMs(),
                                     .actor = std::move(actor),
                                 });
    }

    void unregisterOwner(std::string_view owner) { registry_.unregisterOwner(owner); }

    [[nodiscard]] std::vector<std::string> registeredMessageIdsForOwner(std::string_view owner) const
    {
        return registry_.registeredMessageIdsForOwner(owner);
    }

    [[nodiscard]] std::size_t handlerCount() const { return registry_.handlerCount(); }

  private:
    [[nodiscard]] static uint32_t nextCorrelationId()
    {
        static std::atomic<uint32_t> nextId{1};
        return nextId.fetch_add(1, std::memory_order_relaxed);
    }

    OwnedMessageRegistry<IMessageHandlerBase> registry_;
};

} // namespace PicoLED