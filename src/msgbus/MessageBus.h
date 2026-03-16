#pragma once

#include "msgbus/OwnedMessageRegistry.h"
#include "msgbus/MessageRuntime.h"

namespace PicoLED
{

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

        return std::unexpected(normalizeMessageDispatchError(std::move(result.error()), context));
    }

    template <typename TMessage>
        requires IsMessageContract<TMessage>
    [[nodiscard]] std::expected<NormalizedMessageResult<typename TMessage::Result>, MessageDispatchError>
    dispatchNormalized(const TMessage& message, const MessageContext& context) const
    {
        MessageDispatchResult<typename TMessage::Result> result = dispatch(message, context);
        if (!result.has_value())
        {
            return std::unexpected(std::move(result.error()));
        }

        return normalizeMessageSuccess(std::move(result.value()), context);
    }

    template <typename TMessage>
        requires IsMessageContract<TMessage>
    [[nodiscard]] MessageDispatchResult<typename TMessage::Result>
    dispatch(const TMessage& message, MessageSource source, std::string actor) const
    {
        return dispatch(message, makeMessageContext(source, std::move(actor)));
    }

    template <typename TMessage>
        requires IsMessageContract<TMessage>
    [[nodiscard]] std::expected<NormalizedMessageResult<typename TMessage::Result>, MessageDispatchError>
    dispatchNormalized(const TMessage& message, MessageSource source, std::string actor) const
    {
        return dispatchNormalized(message, makeMessageContext(source, std::move(actor)));
    }

    void unregisterOwner(std::string_view owner) { registry_.unregisterOwner(owner); }

    [[nodiscard]] std::vector<std::string> registeredMessageIdsForOwner(std::string_view owner) const
    {
        return registry_.registeredMessageIdsForOwner(owner);
    }

    [[nodiscard]] std::size_t handlerCount() const { return registry_.handlerCount(); }

    private:
    OwnedMessageRegistry<IMessageHandlerBase> registry_;
};

} // namespace PicoLED