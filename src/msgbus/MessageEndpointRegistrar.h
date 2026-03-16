#pragma once

#include <string_view>

#include "msgbus/JsonMessageBindingRegistry.h"

namespace PicoLED
{

class MessageEndpointRegistrar
{
  public:
    MessageEndpointRegistrar(MessageBus& messageBus, JsonMessageBindingRegistry& bindingRegistry)
        : messageBus_(messageBus), bindingRegistry_(bindingRegistry)
    {
    }

    template <typename TMessage, typename THandler>
        requires IsMessageContract<TMessage>
    [[nodiscard]] bool registerEndpoint(std::string_view owner, THandler& handler, MessageDecoder<TMessage> decoder,
                                        MessageEncoder<typename TMessage::Result> encoder)
    {
        const std::string_view bindingMessageId = messageId<TMessage>();
        if (!bindingRegistry_.registerBinding<TMessage>(bindingMessageId, std::move(decoder), std::move(encoder)))
        {
            return false;
        }

        if (!messageBus_.registerHandler<TMessage>(owner, handler))
        {
            const bool removedBinding = bindingRegistry_.unregisterBinding(bindingMessageId);
            (void)removedBinding;
            return false;
        }

        return true;
    }

  private:
    MessageBus& messageBus_;
    JsonMessageBindingRegistry& bindingRegistry_;
};

} // namespace PicoLED
