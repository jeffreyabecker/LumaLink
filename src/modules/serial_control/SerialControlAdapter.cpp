#include "modules/serial_control/SerialControlAdapter.h"

#include <optional>

#include "kernel/Kernel.h"
#include "observability/Logger.h"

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

void logSerialFailure(Kernel& kernel, const ControlResponseEnvelope& response, std::string_view stage,
                      std::string_view requestId = {}, const std::optional<ControlContractKind> kind = std::nullopt)
{
    std::string message = "Serial control failure: stage=";
    message += stage;
    message += ", code=";
    message += response.code;

    if (kind.has_value())
    {
        message += ", kind=";
        message += controlContractKindName(*kind);
    }

    if (!requestId.empty())
    {
        message += ", id=";
        message += requestId;
    }

    if (!response.message.empty())
    {
        message += ", message=";
        message += response.message;
    }

    kernel.logger().warn(std::move(message), std::string("adapter:serial.control"), response.correlationId);
}

} // namespace

SerialControlAdapter::SerialControlAdapter(Kernel& kernel) : kernel_(kernel)
{
}

ControlResponseEnvelope SerialControlAdapter::handleRequest(const ControlRequestEnvelope& request) const
{
    if (request.kind == ControlContractKind::Event)
    {
        const ControlResponseEnvelope response = makeErrorResponseEnvelope(
            request.correlationId, "CTL_NOT_SUPPORTED", "Event dispatch is not supported by serial control",
            kernel_.controlCatalog().catalogGeneration());
        logSerialFailure(kernel_, response, "dispatch", request.id, request.kind);
        return response;
    }

    const ControlResponseEnvelope response = kernel_.controlDispatcher().dispatch(request, makeSerialContext(request));
    if (!response.ok)
    {
        logSerialFailure(kernel_, response, "dispatch", request.id, request.kind);
    }

    return response;
}

ControlResponseEnvelope SerialControlAdapter::handleJsonRequest(const std::string_view requestJson) const
{
    JsonDocument requestDocument;
    if (deserializeJson(requestDocument, requestJson) != DeserializationError::Ok)
    {
        const ControlResponseEnvelope response = makeErrorResponseEnvelope(
            0, "CTL_PARSE_FAILED", "Request JSON could not be parsed", kernel_.controlCatalog().catalogGeneration());
        logSerialFailure(kernel_, response, "parse");
        return response;
    }

    const ControlRequestParseResult parseResult = parseControlRequestEnvelope(requestDocument);
    if (!parseResult.envelope.has_value())
    {
        const ControlResponseEnvelope response = makeErrorResponseEnvelope(
            0, parseResult.code.empty() ? std::string("CTL_REQUEST_INVALID") : parseResult.code,
            parseResult.message.empty() ? std::string("Request envelope is invalid") : parseResult.message,
            kernel_.controlCatalog().catalogGeneration());
        logSerialFailure(kernel_, response, "envelope");
        return response;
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