#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "msgbus/JsonMessageEnvelope.h"
#include "msgbus/MessageBus.h"

namespace PicoLED
{

template <typename TMessage>
using MessageDecoder = std::function<std::expected<TMessage, MessageDispatchError>(const JsonDocument&)>;

template <typename TResult> using MessageEncoder = std::function<JsonDocument(const TResult&)>;

struct JsonMessageBinding
{
    std::string messageId;
    std::function<JsonMessageResponseEnvelope(const JsonDocument&, const MessageContext&, const MessageBus&)> invoke;
};

class JsonMessageBindingRegistry
{
  public:
    template <typename TMessage>
        requires IsMessageContract<TMessage>
    [[nodiscard]] bool registerBinding(std::string_view bindingMessageId, MessageDecoder<TMessage> decoder,
                                       MessageEncoder<typename TMessage::Result> encoder)
    {
        if (find(bindingMessageId) != nullptr)
        {
            return false;
        }

        bindings_.push_back(JsonMessageBinding{
            .messageId = std::string(bindingMessageId),
            .invoke =
                [bindingMessageId = std::string(bindingMessageId), decoder = std::move(decoder),
                 encoder = std::move(encoder)](const JsonDocument& payloadDocument, const MessageContext& context,
                                               const MessageBus& messageBus)
            {
                const auto decoded = decoder(payloadDocument);
                if (!decoded.has_value())
                {
                    return makeJsonMessageErrorResponseEnvelope(
                        bindingMessageId,
                        normalizeMessageDispatchError(std::move(decoded.error()), context, "MSG_PAYLOAD_INVALID",
                                                      "Message payload is invalid"));
                }

                const auto dispatched = messageBus.dispatchNormalized(*decoded, context);
                if (!dispatched.has_value())
                {
                    return makeJsonMessageErrorResponseEnvelope(bindingMessageId, std::move(dispatched.error()));
                }

                const JsonDocument payload = encoder(dispatched->payload);
                return makeJsonMessageSuccessResponseEnvelope(bindingMessageId, *dispatched, payload);
            },
        });

        return true;
    }

    [[nodiscard]] bool unregisterBinding(std::string_view bindingMessageId)
    {
        const auto initialSize = bindings_.size();
        bindings_.erase(std::remove_if(bindings_.begin(), bindings_.end(),
                                       [bindingMessageId](const JsonMessageBinding& binding)
                                       { return binding.messageId == bindingMessageId; }),
                        bindings_.end());
        return bindings_.size() != initialSize;
    }

    [[nodiscard]] const JsonMessageBinding* find(std::string_view bindingMessageId) const
    {
        for (const JsonMessageBinding& binding : bindings_)
        {
            if (binding.messageId == bindingMessageId)
            {
                return &binding;
            }
        }

        return nullptr;
    }

    [[nodiscard]] std::size_t bindingCount() const { return bindings_.size(); }

  private:
    std::vector<JsonMessageBinding> bindings_;
};

} // namespace PicoLED
