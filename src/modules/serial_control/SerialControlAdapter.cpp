#include "modules/serial_control/SerialControlAdapter.h"

#include <utility>

#include "control/SystemControlContracts.h"
#include "kernel/Kernel.h"
#include "module/ModuleCatalogContracts.h"
#include "modules/palette_control/PaletteControlContracts.h"
#include "modules/serial_control/SerialControlContracts.h"

namespace PicoLED
{

namespace
{

[[nodiscard]] QueryContext makeSerialQueryContext(const ControlRequestEnvelope& request)
{
    return QueryContext{
        .source = ControlSource::Serial,
        .correlationId = request.correlationId,
        .timestampMs = currentTimeMs(),
        .actor = request.actor.empty() ? std::string("serial.control") : request.actor,
    };
}

[[nodiscard]] CommandContext makeSerialCommandContext(const ControlRequestEnvelope& request)
{
    return CommandContext{
        .source = ControlSource::Serial,
        .correlationId = request.correlationId,
        .timestampMs = currentTimeMs(),
        .actor = request.actor.empty() ? std::string("serial.control") : request.actor,
    };
}

template <typename TQuery, typename TResponse>
[[nodiscard]] ControlResponseEnvelope dispatchQuery(Kernel& kernel, const ControlRequestEnvelope& request)
{
    const std::optional<TQuery> query = parseControlPayload<TQuery>(request);
    if (!query.has_value())
    {
        return makeErrorResponseEnvelope(request.correlationId, "CTL_PAYLOAD_INVALID", "Request payload is invalid",
                                         kernel.controlCatalog().catalogGeneration());
    }

    const auto result = kernel.queries().execute<TQuery, TResponse>(*query, makeSerialQueryContext(request));
    return makeQueryResponseEnvelope(result, kernel.controlCatalog().catalogGeneration());
}

template <typename TCommand>
[[nodiscard]] ControlResponseEnvelope dispatchCommand(Kernel& kernel, const ControlRequestEnvelope& request)
{
    const std::optional<TCommand> command = parseControlPayload<TCommand>(request);
    if (!command.has_value())
    {
        return makeErrorResponseEnvelope(request.correlationId, "CTL_PAYLOAD_INVALID", "Request payload is invalid",
                                         kernel.controlCatalog().catalogGeneration());
    }

    const auto result = kernel.commands().execute(*command, makeSerialCommandContext(request));
    return makeCommandResponseEnvelope(result, std::nullopt, kernel.controlCatalog().catalogGeneration());
}

} // namespace

SerialControlAdapter::SerialControlAdapter(Kernel& kernel) : kernel_(kernel)
{
}

ControlResponseEnvelope SerialControlAdapter::handleRequest(const ControlRequestEnvelope& request) const
{
    switch (request.kind)
    {
        case ControlContractKind::Command:
            if (request.id == busTypeKey<ApplySystemStateCommand>())
            {
                return dispatchCommand<ApplySystemStateCommand>(kernel_, request);
            }
            if (request.id == busTypeKey<PaletteControl::UpsertPaletteCommand>())
            {
                return dispatchCommand<PaletteControl::UpsertPaletteCommand>(kernel_, request);
            }
            if (request.id == busTypeKey<PaletteControl::RemovePaletteCommand>())
            {
                return dispatchCommand<PaletteControl::RemovePaletteCommand>(kernel_, request);
            }
            if (request.id == busTypeKey<PaletteControl::ReorderPalettesCommand>())
            {
                return dispatchCommand<PaletteControl::ReorderPalettesCommand>(kernel_, request);
            }
            return makeErrorResponseEnvelope(request.correlationId, "CTL_NOT_SUPPORTED",
                                             "No serial command mapping exists for request id",
                                             kernel_.controlCatalog().catalogGeneration());

        case ControlContractKind::Query:
            if (request.id == busTypeKey<GetControlCatalogQuery>())
            {
                return dispatchQuery<GetControlCatalogQuery, ControlCatalogReadModel>(kernel_, request);
            }
            if (request.id == busTypeKey<GetModuleCatalogQuery>())
            {
                return dispatchQuery<GetModuleCatalogQuery, ModuleCatalogReadModel>(kernel_, request);
            }
            if (request.id == busTypeKey<GetSystemStateQuery>())
            {
                return dispatchQuery<GetSystemStateQuery, SystemStateReadModel>(kernel_, request);
            }
            if (request.id == busTypeKey<PaletteControl::GetPaletteCatalogQuery>())
            {
                return dispatchQuery<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
                    kernel_, request);
            }
            if (request.id == busTypeKey<PaletteControl::GetPaletteQuery>())
            {
                return dispatchQuery<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(kernel_,
                                                                                                        request);
            }
            if (request.id == busTypeKey<SerialControl::GetSerialControlStatusQuery>())
            {
                return dispatchQuery<SerialControl::GetSerialControlStatusQuery,
                                     SerialControl::SerialControlStatusReadModel>(kernel_, request);
            }
            return makeErrorResponseEnvelope(request.correlationId, "CTL_NOT_SUPPORTED",
                                             "No serial query mapping exists for request id",
                                             kernel_.controlCatalog().catalogGeneration());

        case ControlContractKind::Event:
            return makeErrorResponseEnvelope(request.correlationId, "CTL_NOT_SUPPORTED",
                                             "Event dispatch is not supported by serial control",
                                             kernel_.controlCatalog().catalogGeneration());
    }

    return makeErrorResponseEnvelope(request.correlationId, "CTL_NOT_SUPPORTED", "Unsupported control request kind",
                                     kernel_.controlCatalog().catalogGeneration());
}

ControlResponseEnvelope SerialControlAdapter::handleJsonRequest(const std::string_view requestJson) const
{
    JsonDocument requestDocument;
    if (deserializeJson(requestDocument, requestJson) != DeserializationError::Ok)
    {
        return makeErrorResponseEnvelope(0, "CTL_PARSE_FAILED", "Request JSON could not be parsed",
                                         kernel_.controlCatalog().catalogGeneration());
    }

    return handleRequest(ControlRequestEnvelope::fromJsonObject(requestDocument.as<JsonObjectConst>()));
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