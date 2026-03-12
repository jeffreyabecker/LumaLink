#include "modules/serial_control/SerialControlAdapter.h"

#include "kernel/Kernel.h"

namespace PicoLED
{

namespace
{

[[nodiscard]] CommandContext makeSerialContext(const ControlRequestEnvelope& request)
{
    return CommandContext{
        .source = ControlSource::Serial,
        .correlationId = request.correlationId,
        .timestampMs = currentTimeMs(),
        .actor = request.actor.empty() ? std::string("serial.control") : request.actor,
    };
}

} // namespace

SerialControlAdapter::SerialControlAdapter(Kernel& kernel) : kernel_(kernel)
{
}

ControlResponseEnvelope SerialControlAdapter::handleRequest(const ControlRequestEnvelope& request) const
{
    if (request.kind == ControlContractKind::Event)
    {
        return makeErrorResponseEnvelope(request.correlationId, "CTL_NOT_SUPPORTED",
                                         "Event dispatch is not supported by serial control",
                                         kernel_.controlCatalog().catalogGeneration());
    }

    return kernel_.controlDispatcher().dispatch(request, makeSerialContext(request));
}

ControlResponseEnvelope SerialControlAdapter::handleJsonRequest(const std::string_view requestJson) const
{
    JsonDocument requestDocument;
    if (deserializeJson(requestDocument, requestJson) != DeserializationError::Ok)
    {
        return makeErrorResponseEnvelope(0, "CTL_PARSE_FAILED", "Request JSON could not be parsed",
                                         kernel_.controlCatalog().catalogGeneration());
    }

    const ControlRequestParseResult parseResult = parseControlRequestEnvelope(requestDocument);
    if (!parseResult.envelope.has_value())
    {
        return makeErrorResponseEnvelope(
            0, parseResult.code.empty() ? std::string("CTL_REQUEST_INVALID") : parseResult.code,
            parseResult.message.empty() ? std::string("Request envelope is invalid") : parseResult.message,
            kernel_.controlCatalog().catalogGeneration());
    }

    return handleRequest(*parseResult.envelope);
}

std::string SerialControlAdapter::handleJsonRequestAsJson(const std::string_view requestJson) const
{
    const ControlResponseEnvelope response = handleJsonRequest(requestJson);
    const JsonDocument responseDocument = toJsonDocument(response);
    std::string responseJson;
    serializeJson(responseDocument, responseJson);
    return responseJson;
}

} // namespace PicoLED