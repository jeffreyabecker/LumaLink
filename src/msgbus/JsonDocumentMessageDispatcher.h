#pragma once

#include "msgbus/JsonMessageBindingRegistry.h"

namespace PicoLED
{

class IJsonDocumentDispatcher
{
  public:
    virtual ~IJsonDocumentDispatcher() = default;

    [[nodiscard]] virtual JsonDocument dispatch(const JsonDocument& requestDocument,
                                                const MessageContext& context) const = 0;
};

class JsonDocumentMessageDispatcher : public IJsonDocumentDispatcher
{
  public:
    JsonDocumentMessageDispatcher(const MessageBus& messageBus, const JsonMessageBindingRegistry& bindingRegistry)
        : messageBus_(messageBus), bindingRegistry_(bindingRegistry)
    {
    }

    [[nodiscard]] JsonDocument dispatch(const JsonDocument& requestDocument,
                                        const MessageContext& context) const override
    {
        const JsonMessageRequestParseResult parseResult = parseJsonMessageRequestEnvelope(requestDocument);
        if (!parseResult.envelope.has_value())
        {
            return toJsonDocument(makeJsonMessageErrorResponseEnvelope(
                {},
                MessageDispatchError::failed(
                    context.correlationId,
                    parseResult.code.empty() ? std::string("MSG_REQUEST_INVALID") : parseResult.code,
                    parseResult.message.empty() ? std::string("Message request is invalid") : parseResult.message)));
        }

        const JsonMessageRequestEnvelope& request = *parseResult.envelope;
        const JsonMessageBinding* binding = bindingRegistry_.find(request.messageId);
        if (binding == nullptr)
        {
            return toJsonDocument(makeJsonMessageErrorResponseEnvelope(
                request.messageId, MessageDispatchError::unsupported(context.correlationId)));
        }

        return toJsonDocument(binding->invoke(request.payloadDocument, context, messageBus_));
    }

  private:
    const MessageBus& messageBus_;
    const JsonMessageBindingRegistry& bindingRegistry_;
};

} // namespace PicoLED
