#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "kernel/RenderingManager.h"
#include "msgbus/MessageBus.h"
#include "msgbus/rendering/RenderingMessages.h"
#include "render/OutputFactory.h"
#include "render/OutputJson.h"

namespace PicoLED::MsgBus::Rendering
{

namespace Detail
{

[[nodiscard]] inline std::string makeRenderingOutputsSnapshotSchema(const std::string_view outputSchema)
{
    std::string schema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","outputs"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"outputs":{"type":"array","items":)json";
    schema.append(outputSchema.data(), outputSchema.size());
    schema += R"json(}}})json";
    return schema;
}

[[nodiscard]] inline std::string makeRenderingOutputCapabilitiesSnapshotSchema()
{
    return R"json({"type":"object","required":["schemaVersion","capabilityVersion","capabilities"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"capabilityVersion":{"type":"integer","minimum":1},"capabilities":{"type":"array","items":{"type":"object","required":["type","description","configSchema","resourceHints"],"properties":{"type":{"type":"string"},"description":{"type":"string"},"configSchema":{"type":"object"},"resourceHints":{"type":"array","items":{"type":"string"}}}}}}})json";
}

[[nodiscard]] inline std::string makeRenderingSegmentStatesSnapshotSchema()
{
    const std::string_view segmentStateSchema = SegmentRenderStateConfigSchema;
    std::string schema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","segments"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"segments":{"type":"array","items":)json";
    schema.append(segmentStateSchema.data(), segmentStateSchema.size());
    schema += R"json(}}})json";
    return schema;
}

[[nodiscard]] inline std::string makeRenderingSegmentsOverviewSnapshotSchema()
{
    const std::string_view segmentDefinitionSchema = SegmentDefinitionConfigSchema;
    const std::string_view segmentStateSchema = SegmentRenderStateConfigSchema;
    std::string schema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","segments"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"segments":{"type":"array","items":{"type":"object","required":["segment","active"],"properties":{"segment":)json";
    schema.append(segmentDefinitionSchema.data(), segmentDefinitionSchema.size());
    schema += R"json(,"active":{"type":"boolean"},"activeState":)json";
    schema.append(segmentStateSchema.data(), segmentStateSchema.size());
    schema += R"json(}}}}})json";
    return schema;
}

static constexpr std::string_view RenderingOwner = "Rendering";

[[nodiscard]] inline ConfiguredRenderSegmentState makeDefaultConfiguredRenderSegment(const std::string_view segmentKey)
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = segmentKey;
    return segment;
}

[[nodiscard]] inline std::optional<OutputDefinition> findOutputSnapshot(const RenderingManager& renderingManager,
                                                                        const std::string_view outputKey)
{
    for (const OutputDefinition& output : renderingManager.outputsConfig().outputs)
    {
        if (PicoLED::outputKey(output) == outputKey)
        {
            return output;
        }
    }

    return std::nullopt;
}

[[nodiscard]] inline RenderingOutputsSnapshot buildRenderingOutputsSnapshot(const RenderingManager& renderingManager)
{
    RenderingOutputsSnapshot snapshot{
        .schemaVersion = 1,
        .stateVersion = renderingManager.stateVersion(),
    };

    snapshot.outputs.reserve(renderingManager.outputsConfig().outputs.size());
    for (const OutputDefinition& output : renderingManager.outputsConfig().outputs)
    {
        snapshot.outputs.push_back(output);
    }

    return snapshot;
}

[[nodiscard]] inline RenderingOutputCapabilitiesSnapshot
buildRenderingOutputCapabilitiesSnapshot(const OutputFactory& outputFactory)
{
    RenderingOutputCapabilitiesSnapshot snapshot{};
    const auto descriptors = outputFactory.descriptors();
    snapshot.capabilities.reserve(descriptors.size());

    JsonDocument catalogSchemaDocument;
    const auto catalogSchemaError = deserializeJson(catalogSchemaDocument, outputFactory.catalogOutputConfigSchema());
    const JsonObjectConst catalogSchemaObject =
        catalogSchemaError ? JsonObjectConst() : catalogSchemaDocument.as<JsonObjectConst>();

    for (const OutputTypeDescriptor* descriptor : descriptors)
    {
        if (descriptor == nullptr)
        {
            continue;
        }

        RenderingOutputTypeCapability capability;
        capability.type = std::string(descriptor->type());
        capability.description = std::string(descriptor->description());

        if (!catalogSchemaObject.isNull())
        {
            for (JsonVariantConst schemaVariant : catalogSchemaObject["oneOf"].as<JsonArrayConst>())
            {
                const JsonObjectConst schemaObject = schemaVariant.as<JsonObjectConst>();
                const JsonVariantConst typeProperty = schemaObject["properties"]["tp"];
                const JsonVariantConst driverProperty = schemaObject["properties"]["drv"];
                const std::string_view typeConst = typeProperty.isNull() ? "" : (typeProperty["const"] | "");
                const std::string_view driverConst = driverProperty.isNull() ? "" : (driverProperty["const"] | "");

                if (typeConst == descriptor->type() || driverConst == descriptor->type())
                {
                    capability.configSchema.set(schemaObject);
                    break;
                }
            }
        }

        for (const std::string_view resourceHint : descriptor->metadata().resourceHints)
        {
            capability.resourceHints.emplace_back(resourceHint);
        }

        snapshot.capabilities.push_back(std::move(capability));
    }

    return snapshot;
}

[[nodiscard]] inline std::optional<SegmentDefinitionConfig>
findSegmentDefinitionSnapshot(const RenderingManager& renderingManager, const std::string_view segmentKey)
{
    for (const SegmentDefinitionConfig& segment : renderingManager.segmentConfig().segments)
    {
        if (segment.key == segmentKey)
        {
            return segment;
        }
    }

    return std::nullopt;
}

[[nodiscard]] inline SegmentRenderStateConfig toSegmentRenderStateConfig(const ConfiguredRenderSegmentState& segment)
{
    SegmentRenderStateConfig entry;
    entry.segmentKey = segment.segmentKey;
    entry.enabled = segment.enabled;
    entry.renderMode = segment.renderMode;
    entry.paletteSource = segment.paletteSource;
    entry.paletteParameters.reserve(segment.paletteParameters.size());
    for (const RenderPaletteParameterDto& parameter : segment.paletteParameters)
    {
        entry.paletteParameters.push_back(RenderPaletteParameterConfig{parameter.id, parameter.value});
    }

    entry.effectStages.reserve(segment.effectStages.size());
    for (const ConfiguredRenderEffectStage& effectStage : segment.effectStages)
    {
        RenderEffectStageConfig stageConfig;
        stageConfig.effectId = effectStage.requestedEffectId;
        stageConfig.enabled = effectStage.enabled;
        stageConfig.parameters.reserve(effectStage.parameterValues.size());
        for (const RenderEffectParameterDto& parameter : effectStage.parameterValues)
        {
            stageConfig.parameters.push_back(RenderEffectParameterConfig{parameter.id, parameter.value});
        }

        entry.effectStages.push_back(std::move(stageConfig));
    }

    return entry;
}

[[nodiscard]] inline std::optional<SegmentRenderStateConfig>
findSegmentStateSnapshot(const RenderingManager& renderingManager, const std::string_view segmentKey)
{
    for (const ConfiguredRenderSegmentState& segment : renderingManager.configuredSegments())
    {
        if (segment.segmentKey == segmentKey)
        {
            return toSegmentRenderStateConfig(segment);
        }
    }

    return std::nullopt;
}

[[nodiscard]] inline RenderingSegmentStatesSnapshot
buildRenderingSegmentStatesSnapshot(const RenderingManager& renderingManager)
{
    RenderingSegmentStatesSnapshot snapshot{
        .schemaVersion = 1,
        .stateVersion = renderingManager.stateVersion(),
    };

    snapshot.segments.reserve(renderingManager.configuredSegments().size());
    for (const ConfiguredRenderSegmentState& segment : renderingManager.configuredSegments())
    {
        snapshot.segments.push_back(toSegmentRenderStateConfig(segment));
    }

    return snapshot;
}

[[nodiscard]] inline RenderingSegmentsOverviewSnapshot
buildRenderingSegmentsOverviewSnapshot(const RenderingManager& renderingManager)
{
    RenderingSegmentsOverviewSnapshot snapshot{
        .schemaVersion = 1,
        .stateVersion = renderingManager.stateVersion(),
    };

    snapshot.segments.reserve(renderingManager.segmentConfig().segments.size());
    for (const SegmentDefinitionConfig& segmentDefinition : renderingManager.segmentConfig().segments)
    {
        RenderingSegmentOverviewEntry entry;
        entry.segment = segmentDefinition;

        const auto activeState = findSegmentStateSnapshot(renderingManager, segmentDefinition.key);
        entry.active = activeState.has_value();
        if (activeState.has_value())
        {
            entry.activeState = std::move(*activeState);
        }

        snapshot.segments.push_back(std::move(entry));
    }

    return snapshot;
}

[[nodiscard]] inline std::expected<RenderingMutationResponse, std::vector<MessageDispatchError>>
makeRenderingMutationSuccess(const uint32_t previousStateVersion, const uint32_t stateVersion)
{
    return RenderingMutationResponse{
        .schemaVersion = 1,
        .stateVersion = stateVersion,
        .previousStateVersion = previousStateVersion,
    };
}

[[nodiscard]] inline std::unexpected<std::vector<MessageDispatchError>>
makeRenderingFailure(const MessageContext& context, std::string code, std::string message)
{
    return std::unexpected(
        std::vector{MessageDispatchError::failed(context.correlationId, std::move(code), std::move(message))});
}

template <typename TMessage>
[[nodiscard]] inline std::expected<TMessage, MessageDispatchError>
makeRenderingInvalidPayload(MessageDispatchError error)
{
    return std::unexpected(std::move(error));
}

template <typename TMessage>
[[nodiscard]] inline std::expected<TMessage, MessageDispatchError> makeRenderingInvalidPayload(std::string message)
{
    return makeRenderingInvalidPayload<TMessage>(
        MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode), std::move(message)));
}

[[nodiscard]] inline std::expected<PostRenderingOutputsMessage, MessageDispatchError>
parsePostRenderingOutputsMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireObjectField(json, "output", "Field 'output' must be a JSON object");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<PostRenderingOutputsMessage>(*error);
    }

    return PostRenderingOutputsMessage{
        .output = OutputDefinition(json["output"].as<JsonObjectConst>()),
    };
}

[[nodiscard]] inline std::expected<DeleteRenderingOutputMessage, MessageDispatchError>
parseDeleteRenderingOutputMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "outputKey", "Field 'outputKey' must be a string");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<DeleteRenderingOutputMessage>(*error);
    }

    return DeleteRenderingOutputMessage{.outputKey = json["outputKey"] | ""};
}

[[nodiscard]] inline std::expected<PostRenderingSegmentsMessage, MessageDispatchError>
parsePostRenderingSegmentsMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireObjectField(json, "segment", "Field 'segment' must be a JSON object");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<PostRenderingSegmentsMessage>(*error);
    }

    return PostRenderingSegmentsMessage{
        .segment = Detail::parseSegmentDefinitionConfig(json["segment"].as<JsonObjectConst>()),
    };
}

[[nodiscard]] inline std::expected<DeleteRenderingSegmentDefinitionMessage, MessageDispatchError>
parseDeleteRenderingSegmentDefinitionMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<DeleteRenderingSegmentDefinitionMessage>(*error);
    }

    return DeleteRenderingSegmentDefinitionMessage{.segmentKey = json["segmentKey"] | ""};
}

[[nodiscard]] inline std::expected<PutRenderingSegmentStateMessage, MessageDispatchError>
parsePutRenderingSegmentStateMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<PutRenderingSegmentStateMessage>(*error);
    }

    return PutRenderingSegmentStateMessage{.segmentKey = json["segmentKey"] | ""};
}

[[nodiscard]] inline std::expected<DeleteRenderingSegmentStateMessage, MessageDispatchError>
parseDeleteRenderingSegmentStateMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<DeleteRenderingSegmentStateMessage>(*error);
    }

    return DeleteRenderingSegmentStateMessage{.segmentKey = json["segmentKey"] | ""};
}

[[nodiscard]] inline std::expected<PutRenderingSegmentStateRenderModeMessage, MessageDispatchError>
parsePutRenderingSegmentStateRenderModeMessage(const JsonObjectConst& json, const MessageContext&)
{
    static constexpr std::array<std::string_view, 3> AllowedRenderModes = {"off", "effect", "external"};

    ValidationBuilder validation;
    validation.requireStringNotEmpty(json, "segmentKey").requireStringEnum(json, "renderMode", AllowedRenderModes);

    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<PutRenderingSegmentStateRenderModeMessage>(*error);
    }

    SegmentRenderMode parsedRenderMode = SegmentRenderMode::Effect;
    if (!tryParseSegmentRenderMode(json["renderMode"] | "", parsedRenderMode))
    {
        return makeRenderingInvalidPayload<PutRenderingSegmentStateRenderModeMessage>(
            "Field 'renderMode' must be one of off, effect, or external");
    }

    return PutRenderingSegmentStateRenderModeMessage{
        .segmentKey = json["segmentKey"] | "",
        .renderMode = json["renderMode"] | "",
    };
}

[[nodiscard]] inline std::expected<PutRenderingSegmentStateEnabledMessage, MessageDispatchError>
parsePutRenderingSegmentStateEnabledMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    if (!json["enabled"].is<bool>())
    {
        validation.require(MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                                        "Field 'enabled' must be a boolean"));
    }

    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<PutRenderingSegmentStateEnabledMessage>(*error);
    }

    return PutRenderingSegmentStateEnabledMessage{
        .segmentKey = json["segmentKey"] | "",
        .enabled = json["enabled"] | true,
    };
}

[[nodiscard]] inline std::expected<PutRenderingSegmentStatePaletteMessage, MessageDispatchError>
parsePutRenderingSegmentStatePaletteMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string")
        .requireStringField(json, "paletteSource", "Field 'paletteSource' must be a string");

    if (!json["paletteParameters"].isNull())
    {
        validation.requireArrayField(json, "paletteParameters", "Field 'paletteParameters' must be an array");
    }

    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<PutRenderingSegmentStatePaletteMessage>(*error);
    }

    PutRenderingSegmentStatePaletteMessage message;
    message.segmentKey = json["segmentKey"] | "";
    message.paletteSource = json["paletteSource"] | "";

    const JsonArrayConst parametersJson = json["paletteParameters"].as<JsonArrayConst>();
    message.paletteParameters.reserve(parametersJson.size());
    for (JsonVariantConst parameterValue : parametersJson)
    {
        message.paletteParameters.push_back(
            Detail::parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
    }

    return message;
}

[[nodiscard]] inline std::expected<PutRenderingSegmentStateEffectStageMessage, MessageDispatchError>
parsePutRenderingSegmentStateEffectStageMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string")
        .requireUint32Field(json, "stageIndex", "Field 'stageIndex' must be a non-negative integer")
        .requireObjectField(json, "effectStage", "Field 'effectStage' must be a JSON object");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<PutRenderingSegmentStateEffectStageMessage>(*error);
    }

    return PutRenderingSegmentStateEffectStageMessage{
        .segmentKey = json["segmentKey"] | "",
        .stageIndex = json["stageIndex"] | 0U,
        .effectStage = Detail::parseRenderEffectStageConfig(json["effectStage"].as<JsonObjectConst>()),
    };
}

[[nodiscard]] inline std::expected<DeleteRenderingSegmentStateEffectStageMessage, MessageDispatchError>
parseDeleteRenderingSegmentStateEffectStageMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string")
        .requireUint32Field(json, "stageIndex", "Field 'stageIndex' must be a non-negative integer");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<DeleteRenderingSegmentStateEffectStageMessage>(*error);
    }

    return DeleteRenderingSegmentStateEffectStageMessage{
        .segmentKey = json["segmentKey"] | "",
        .stageIndex = json["stageIndex"] | 0U,
    };
}

[[nodiscard]] inline std::expected<PutRenderingSegmentStateEffectStagesMessage, MessageDispatchError>
parsePutRenderingSegmentStateEffectStagesMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string")
        .requireArrayField(json, "effectStages", "Field 'effectStages' must be an array");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<PutRenderingSegmentStateEffectStagesMessage>(*error);
    }

    PutRenderingSegmentStateEffectStagesMessage message;
    message.segmentKey = json["segmentKey"] | "";

    const JsonArrayConst effectStagesJson = json["effectStages"].as<JsonArrayConst>();
    message.effectStages.reserve(effectStagesJson.size());
    for (JsonVariantConst stageValue : effectStagesJson)
    {
        message.effectStages.push_back(Detail::parseRenderEffectStageConfig(stageValue.as<JsonObjectConst>()));
    }

    return message;
}

[[nodiscard]] inline std::expected<PutRenderingSegmentStateDisplayMessage, MessageDispatchError>
parsePutRenderingSegmentStateDisplayMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string")
        .requireStringField(json, "colors", "Field 'colors' must be a string");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<PutRenderingSegmentStateDisplayMessage>(*error);
    }

    PutRenderingSegmentStateDisplayMessage message;
    message.segmentKey = json["segmentKey"] | "";

    std::string error;
    if (!Detail::decodeDisplayColors(json["colors"] | "", message.colors, error))
    {
        return makeRenderingInvalidPayload<PutRenderingSegmentStateDisplayMessage>(std::move(error));
    }

    return message;
}

[[nodiscard]] inline std::expected<GetRenderingOutputMessage, MessageDispatchError>
parseGetRenderingOutputMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "outputKey", "Field 'outputKey' must be a string");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<GetRenderingOutputMessage>(*error);
    }

    return GetRenderingOutputMessage{.outputKey = json["outputKey"] | ""};
}

[[nodiscard]] inline std::expected<GetRenderingSegmentDefinitionMessage, MessageDispatchError>
parseGetRenderingSegmentDefinitionMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<GetRenderingSegmentDefinitionMessage>(*error);
    }

    return GetRenderingSegmentDefinitionMessage{.segmentKey = json["segmentKey"] | ""};
}

[[nodiscard]] inline std::expected<GetRenderingSegmentStateMessage, MessageDispatchError>
parseGetRenderingSegmentStateMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return makeRenderingInvalidPayload<GetRenderingSegmentStateMessage>(*error);
    }

    return GetRenderingSegmentStateMessage{.segmentKey = json["segmentKey"] | ""};
}

[[nodiscard]] inline std::expected<JsonDocument, MessageDispatchError>
serializeRenderingMutationResponseResult(RenderingMutationResponse response, const MessageContext&)
{
    return serializeRenderingMutationResponse(response);
}

[[nodiscard]] inline std::expected<JsonDocument, MessageDispatchError>
serializeRenderingOutputSnapshotResult(RenderingOutputSnapshot snapshot, const MessageContext&)
{
    return serializeRenderingOutputSnapshot(snapshot);
}

[[nodiscard]] inline std::expected<JsonDocument, MessageDispatchError>
serializeRenderingOutputsSnapshotResult(RenderingOutputsSnapshot snapshot, const MessageContext&)
{
    return serializeRenderingOutputsSnapshot(snapshot);
}

[[nodiscard]] inline std::expected<JsonDocument, MessageDispatchError>
serializeRenderingOutputCapabilitiesSnapshotResult(RenderingOutputCapabilitiesSnapshot snapshot, const MessageContext&)
{
    return serializeRenderingOutputCapabilitiesSnapshot(snapshot);
}

[[nodiscard]] inline std::expected<JsonDocument, MessageDispatchError>
serializeRenderingSegmentDefinitionSnapshotResult(RenderingSegmentDefinitionSnapshot snapshot, const MessageContext&)
{
    return serializeRenderingSegmentDefinitionSnapshot(snapshot);
}

[[nodiscard]] inline std::expected<JsonDocument, MessageDispatchError>
serializeRenderingSegmentStateSnapshotResult(RenderingSegmentStateSnapshot snapshot, const MessageContext&)
{
    return serializeRenderingSegmentStateSnapshot(snapshot);
}

[[nodiscard]] inline std::expected<JsonDocument, MessageDispatchError>
serializeRenderingSegmentStatesSnapshotResult(RenderingSegmentStatesSnapshot snapshot, const MessageContext&)
{
    return serializeRenderingSegmentStatesSnapshot(snapshot);
}

[[nodiscard]] inline std::expected<JsonDocument, MessageDispatchError>
serializeRenderingSegmentsOverviewSnapshotResult(RenderingSegmentsOverviewSnapshot snapshot, const MessageContext&)
{
    return serializeRenderingSegmentsOverviewSnapshot(snapshot);
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handlePostRenderingOutputsMessage(RenderingManager& renderingManager, PostRenderingOutputsMessage&& message,
                                  const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Output command handler is not initialized");
    }

    const uint32_t previousStateVersion = renderingManager.stateVersion();
    if (!renderingManager.addOutput(std::move(message.output)))
    {
        return makeRenderingFailure(context, "OUTPUT_ADD_FAILED", "Output add was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handleDeleteRenderingOutputMessage(RenderingManager& renderingManager, DeleteRenderingOutputMessage&& message,
                                   const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Output command handler is not initialized");
    }

    if (!findOutputSnapshot(renderingManager, message.outputKey).has_value())
    {
        return makeRenderingFailure(context, "RENDERING_OUTPUT_NOT_FOUND", "Requested output was not found");
    }

    const uint32_t previousStateVersion = renderingManager.stateVersion();
    if (!renderingManager.removeOutput(message.outputKey))
    {
        return makeRenderingFailure(context, "OUTPUT_REMOVE_FAILED", "Output remove was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handlePostRenderingSegmentsMessage(RenderingManager& renderingManager, PostRenderingSegmentsMessage&& message,
                                   const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment command handler is not initialized");
    }

    const uint32_t previousStateVersion = renderingManager.stateVersion();
    if (!renderingManager.addSegmentDefinition(std::move(message.segment)))
    {
        return makeRenderingFailure(context, "SEGMENT_ADD_FAILED", "Segment add was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handleDeleteRenderingSegmentDefinitionMessage(RenderingManager& renderingManager,
                                              DeleteRenderingSegmentDefinitionMessage&& message,
                                              const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment command handler is not initialized");
    }

    if (!findSegmentDefinitionSnapshot(renderingManager, message.segmentKey).has_value())
    {
        return makeRenderingFailure(context, "RENDERING_SEGMENT_NOT_FOUND",
                                    "Requested segment definition was not found");
    }

    const uint32_t previousStateVersion = renderingManager.stateVersion();
    if (!renderingManager.removeSegmentDefinition(message.segmentKey))
    {
        return makeRenderingFailure(context, "SEGMENT_REMOVE_FAILED", "Segment remove was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handlePutRenderingSegmentStateMessage(RenderingManager& renderingManager, PutRenderingSegmentStateMessage&& message,
                                      const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment state command handler is not initialized");
    }

    if (!findSegmentDefinitionSnapshot(renderingManager, message.segmentKey).has_value())
    {
        return makeRenderingFailure(context, "RENDERING_SEGMENT_NOT_FOUND",
                                    "Requested segment definition was not found");
    }

    const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
    if (!renderingManager.stageSegment(makeDefaultConfiguredRenderSegment(message.segmentKey)))
    {
        return makeRenderingFailure(context, "SEGMENT_STATE_UPSERT_FAILED", "Segment state update was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stagedStateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handleDeleteRenderingSegmentStateMessage(RenderingManager& renderingManager,
                                         DeleteRenderingSegmentStateMessage&& message, const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment state command handler is not initialized");
    }

    if (!findSegmentStateSnapshot(renderingManager, message.segmentKey).has_value())
    {
        return makeRenderingFailure(context, "RENDERING_SEGMENT_STATE_NOT_FOUND",
                                    "Requested segment state was not found");
    }

    const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
    if (!renderingManager.stageRemoveSegment(message.segmentKey))
    {
        return makeRenderingFailure(context, "SEGMENT_STATE_REMOVE_FAILED", "Segment state remove was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stagedStateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handlePutRenderingSegmentStateRenderModeMessage(RenderingManager& renderingManager,
                                                PutRenderingSegmentStateRenderModeMessage&& message,
                                                const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment render mode command handler is not initialized");
    }

    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    if (!tryParseSegmentRenderMode(message.renderMode, renderMode))
    {
        return makeRenderingFailure(context, "SEGMENT_RENDER_MODE_INVALID", "Segment render mode update was rejected");
    }

    const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
    if (!renderingManager.stageSegmentRenderMode(message.segmentKey, renderMode))
    {
        return makeRenderingFailure(context, "SEGMENT_RENDER_MODE_SET_FAILED",
                                    "Segment render mode update was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stagedStateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse> handlePutRenderingSegmentStateEnabledMessage(
    RenderingManager& renderingManager, PutRenderingSegmentStateEnabledMessage&& message, const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment enabled command handler is not initialized");
    }

    const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
    if (!renderingManager.stageSegmentEnabled(message.segmentKey, message.enabled))
    {
        return makeRenderingFailure(context, "SEGMENT_ENABLED_SET_FAILED", "Segment enabled update was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stagedStateVersion());
}

[[nodiscard]] inline std::vector<RenderPaletteParameterDto>
toRenderPaletteParameterDtos(const std::vector<RenderPaletteParameterConfig>& parameters)
{
    std::vector<RenderPaletteParameterDto> paletteParameters;
    paletteParameters.reserve(parameters.size());
    for (const RenderPaletteParameterConfig& parameter : parameters)
    {
        paletteParameters.push_back(RenderPaletteParameterDto{parameter.id, parameter.value});
    }

    return paletteParameters;
}

[[nodiscard]] inline std::vector<RenderEffectParameterDto>
toRenderEffectParameterDtos(const std::vector<RenderEffectParameterConfig>& parameters)
{
    std::vector<RenderEffectParameterDto> effectParameters;
    effectParameters.reserve(parameters.size());
    for (const RenderEffectParameterConfig& parameter : parameters)
    {
        effectParameters.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
    }

    return effectParameters;
}

[[nodiscard]] inline ConfiguredRenderEffectStage
toConfiguredRenderEffectStage(const RenderEffectStageConfig& stageConfig)
{
    ConfiguredRenderEffectStage stage;
    stage.requestedEffectId = stageConfig.effectId;
    stage.enabled = stageConfig.enabled;
    stage.parameterValues = toRenderEffectParameterDtos(stageConfig.parameters);
    return stage;
}

[[nodiscard]] inline std::vector<ConfiguredRenderEffectStage>
toConfiguredRenderEffectStages(const std::vector<RenderEffectStageConfig>& stages)
{
    std::vector<ConfiguredRenderEffectStage> configuredStages;
    configuredStages.reserve(stages.size());
    for (const RenderEffectStageConfig& stage : stages)
    {
        configuredStages.push_back(toConfiguredRenderEffectStage(stage));
    }

    return configuredStages;
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse> handlePutRenderingSegmentStatePaletteMessage(
    RenderingManager& renderingManager, PutRenderingSegmentStatePaletteMessage&& message, const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment palette command handler is not initialized");
    }

    const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
    if (!renderingManager.stageSegmentPalette(message.segmentKey, std::move(message.paletteSource),
                                              toRenderPaletteParameterDtos(message.paletteParameters)))
    {
        return makeRenderingFailure(context, "SEGMENT_PALETTE_SET_FAILED", "Segment palette update was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stagedStateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handlePutRenderingSegmentStateEffectStageMessage(RenderingManager& renderingManager,
                                                 PutRenderingSegmentStateEffectStageMessage&& message,
                                                 const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment effect stage command handler is not initialized");
    }

    const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
    if (!renderingManager.stageSegmentEffectStage(message.segmentKey, message.stageIndex,
                                                  toConfiguredRenderEffectStage(message.effectStage)))
    {
        return makeRenderingFailure(context, "SEGMENT_EFFECT_STAGE_SET_FAILED",
                                    "Segment effect stage update was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stagedStateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handleDeleteRenderingSegmentStateEffectStageMessage(RenderingManager& renderingManager,
                                                    DeleteRenderingSegmentStateEffectStageMessage&& message,
                                                    const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment effect stage command handler is not initialized");
    }

    const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
    if (!renderingManager.stageRemoveSegmentEffectStage(message.segmentKey, message.stageIndex))
    {
        return makeRenderingFailure(context, "SEGMENT_EFFECT_STAGE_REMOVE_FAILED",
                                    "Segment effect stage remove was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stagedStateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handlePutRenderingSegmentStateEffectStagesMessage(RenderingManager& renderingManager,
                                                  PutRenderingSegmentStateEffectStagesMessage&& message,
                                                  const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment effect stages command handler is not initialized");
    }

    const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
    if (!renderingManager.stageSegmentEffectStages(message.segmentKey,
                                                   toConfiguredRenderEffectStages(message.effectStages)))
    {
        return makeRenderingFailure(context, "SEGMENT_EFFECT_STAGES_SET_FAILED",
                                    "Segment effect stages update was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stagedStateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handlePostRenderingApplyMessage(RenderingManager& renderingManager, PostRenderingApplyMessage&& message,
                                const MessageContext& context)
{
    (void)message;

    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Apply command handler is not initialized");
    }

    const uint32_t previousStateVersion = renderingManager.stateVersion();
    if (!renderingManager.applyStagedSegments())
    {
        return makeRenderingFailure(context, "RENDERING_APPLY_FAILED", "Rendering apply was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse>
handlePostRenderingDiscardMessage(RenderingManager& renderingManager, PostRenderingDiscardMessage&& message,
                                  const MessageContext& context)
{
    (void)message;

    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Discard command handler is not initialized");
    }

    const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
    if (!renderingManager.discardStagedSegments())
    {
        return makeRenderingFailure(context, "RENDERING_DISCARD_FAILED", "Rendering discard was rejected");
    }

    return makeRenderingMutationSuccess(previousStateVersion, renderingManager.stateVersion());
}

[[nodiscard]] inline MessageDispatchResult<RenderingMutationResponse> handlePutRenderingSegmentStateDisplayMessage(
    RenderingManager& renderingManager, PutRenderingSegmentStateDisplayMessage&& message, const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_COMMAND_UNAVAILABLE",
                                    "Segment display command handler is not initialized");
    }

    const uint32_t stateVersion = renderingManager.stateVersion();
    if (!renderingManager.setSegmentDisplay(message.segmentKey, std::move(message.colors)))
    {
        return makeRenderingFailure(context, "SEGMENT_DISPLAY_SET_FAILED", "Segment display update was rejected");
    }

    return makeRenderingMutationSuccess(stateVersion, stateVersion);
}

[[nodiscard]] inline MessageDispatchResult<RenderingOutputSnapshot>
handleGetRenderingOutputMessage(RenderingManager& renderingManager, GetRenderingOutputMessage&& message,
                                const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_QUERY_UNAVAILABLE", "Output query handler is not initialized");
    }

    const auto output = findOutputSnapshot(renderingManager, message.outputKey);
    if (!output.has_value())
    {
        return makeRenderingFailure(context, "RENDERING_OUTPUT_NOT_FOUND", "Requested output was not found");
    }

    return RenderingOutputSnapshot{
        .schemaVersion = 1,
        .stateVersion = renderingManager.stateVersion(),
        .output = std::move(*output),
    };
}

[[nodiscard]] inline MessageDispatchResult<RenderingOutputsSnapshot>
handleGetRenderingOutputsMessage(RenderingManager& renderingManager, GetRenderingOutputsMessage&& message,
                                 const MessageContext& context)
{
    (void)message;

    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_QUERY_UNAVAILABLE",
                                    "Output list query handler is not initialized");
    }

    return buildRenderingOutputsSnapshot(renderingManager);
}

[[nodiscard]] inline MessageDispatchResult<RenderingOutputCapabilitiesSnapshot>
handleGetRenderingOutputCapabilitiesMessage(const OutputFactory& outputFactory,
                                            GetRenderingOutputCapabilitiesMessage&& message,
                                            const MessageContext& context)
{
    (void)message;
    (void)context;
    return buildRenderingOutputCapabilitiesSnapshot(outputFactory);
}

[[nodiscard]] inline MessageDispatchResult<RenderingSegmentDefinitionSnapshot>
handleGetRenderingSegmentDefinitionMessage(RenderingManager& renderingManager,
                                           GetRenderingSegmentDefinitionMessage&& message,
                                           const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_QUERY_UNAVAILABLE",
                                    "Segment definition query handler is not initialized");
    }

    const auto segment = findSegmentDefinitionSnapshot(renderingManager, message.segmentKey);
    if (!segment.has_value())
    {
        return makeRenderingFailure(context, "RENDERING_SEGMENT_NOT_FOUND",
                                    "Requested segment definition was not found");
    }

    return RenderingSegmentDefinitionSnapshot{
        .schemaVersion = 1,
        .stateVersion = renderingManager.stateVersion(),
        .segment = std::move(*segment),
    };
}

[[nodiscard]] inline MessageDispatchResult<RenderingSegmentStateSnapshot>
handleGetRenderingSegmentStateMessage(RenderingManager& renderingManager, GetRenderingSegmentStateMessage&& message,
                                      const MessageContext& context)
{
    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_QUERY_UNAVAILABLE",
                                    "Segment state query handler is not initialized");
    }

    const auto segment = findSegmentStateSnapshot(renderingManager, message.segmentKey);
    if (!segment.has_value())
    {
        return makeRenderingFailure(context, "RENDERING_SEGMENT_STATE_NOT_FOUND",
                                    "Requested segment state was not found");
    }

    return RenderingSegmentStateSnapshot{
        .schemaVersion = 1,
        .stateVersion = renderingManager.stateVersion(),
        .segment = std::move(*segment),
    };
}

[[nodiscard]] inline MessageDispatchResult<RenderingSegmentStatesSnapshot>
handleGetRenderingSegmentStatesMessage(RenderingManager& renderingManager, GetRenderingSegmentStatesMessage&& message,
                                       const MessageContext& context)
{
    (void)message;

    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_QUERY_UNAVAILABLE",
                                    "Segment states query handler is not initialized");
    }

    return buildRenderingSegmentStatesSnapshot(renderingManager);
}

[[nodiscard]] inline MessageDispatchResult<RenderingSegmentsOverviewSnapshot>
handleGetRenderingSegmentsOverviewMessage(RenderingManager& renderingManager,
                                          GetRenderingSegmentsOverviewMessage&& message, const MessageContext& context)
{
    (void)message;

    if (!renderingManager.ready())
    {
        return makeRenderingFailure(context, "RENDERING_QUERY_UNAVAILABLE",
                                    "Segments overview query handler is not initialized");
    }

    return buildRenderingSegmentsOverviewSnapshot(renderingManager);
}

} // namespace Detail

[[nodiscard]] inline bool registerRenderingMessages(MessageBus& messageBus, RenderingManager& renderingManager,
                                                    const OutputFactory& outputFactory)
{
    const std::string outputConfigSchema = outputFactory.catalogOutputConfigSchema();
    const std::string postRenderingOutputsMessageSchema =
        std::string(R"json({"type":"object","required":["output"],"properties":{"output":)json") + outputConfigSchema +
        R"json(}})json";
    const std::string renderingOutputSnapshotSchema = outputFactory.catalogOutputReadModelSchema();
    const std::string renderingOutputsSnapshotSchema = Detail::makeRenderingOutputsSnapshotSchema(outputConfigSchema);
    const std::string renderingOutputCapabilitiesSnapshotSchema =
        Detail::makeRenderingOutputCapabilitiesSnapshotSchema();
    const std::string renderingSegmentStatesSnapshotSchema = Detail::makeRenderingSegmentStatesSnapshotSchema();
    const std::string renderingSegmentsOverviewSnapshotSchema = Detail::makeRenderingSegmentsOverviewSnapshotSchema();

    return messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PostRenderingOutputsMessage>{
                   .messageId = PostRenderingOutputsMessage::MessageId,
                   .messageSchema = postRenderingOutputsMessageSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PostRenderingOutputsMessage::MessageId,
                       {Control::makeHttpPostTransportBinding("/rendering/outputs")}),
                   .invoke = [&renderingManager](PostRenderingOutputsMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<RenderingMutationResponse>
                   { return Detail::handlePostRenderingOutputsMessage(renderingManager, std::move(message), context); },
                   .deserializePayload = Detail::parsePostRenderingOutputsMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<DeleteRenderingOutputMessage>{
                   .messageId = DeleteRenderingOutputMessage::MessageId,
                   .messageSchema = DeleteRenderingOutputMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       DeleteRenderingOutputMessage::MessageId,
                       {Control::makeHttpDeleteTransportBinding(
                           "/rendering/output",
                           {Control::makeTransportBindingParameter("query", "outputKey", "outputKey")})}),
                   .invoke = [&renderingManager](DeleteRenderingOutputMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handleDeleteRenderingOutputMessage(renderingManager, std::move(message), context);
                   },
                   .deserializePayload = Detail::parseDeleteRenderingOutputMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<GetRenderingOutputsMessage>{
                   .messageId = GetRenderingOutputsMessage::MessageId,
                   .messageSchema = GetRenderingOutputsMessage::JsonSchema,
                   .responseSchema = renderingOutputsSnapshotSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetRenderingOutputsMessage::MessageId,
                       {Control::makeHttpGetTransportBinding("/rendering/outputs")}, true),
                   .invoke = [&renderingManager](GetRenderingOutputsMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<RenderingOutputsSnapshot>
                   { return Detail::handleGetRenderingOutputsMessage(renderingManager, std::move(message), context); },
                   .deserializePayload = {},
                   .serializeResult = Detail::serializeRenderingOutputsSnapshotResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<GetRenderingOutputCapabilitiesMessage>{
                   .messageId = GetRenderingOutputCapabilitiesMessage::MessageId,
                   .messageSchema = GetRenderingOutputCapabilitiesMessage::JsonSchema,
                   .responseSchema = renderingOutputCapabilitiesSnapshotSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetRenderingOutputCapabilitiesMessage::MessageId,
                       {Control::makeHttpGetTransportBinding("/rendering/output-capabilities")}, true),
                   .invoke = [&outputFactory](GetRenderingOutputCapabilitiesMessage&& message,
                                              const MessageContext& context)
                       -> MessageDispatchResult<RenderingOutputCapabilitiesSnapshot>
                   {
                       return Detail::handleGetRenderingOutputCapabilitiesMessage(outputFactory, std::move(message),
                                                                                  context);
                   },
                   .deserializePayload = {},
                   .serializeResult = Detail::serializeRenderingOutputCapabilitiesSnapshotResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<GetRenderingSegmentStatesMessage>{
                   .messageId = GetRenderingSegmentStatesMessage::MessageId,
                   .messageSchema = GetRenderingSegmentStatesMessage::JsonSchema,
                   .responseSchema = renderingSegmentStatesSnapshotSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetRenderingSegmentStatesMessage::MessageId,
                       {Control::makeHttpGetTransportBinding("/rendering/segment-states")}, true),
                   .invoke = [&renderingManager](
                                 GetRenderingSegmentStatesMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingSegmentStatesSnapshot>
                   {
                       return Detail::handleGetRenderingSegmentStatesMessage(renderingManager, std::move(message),
                                                                             context);
                   },
                   .deserializePayload = {},
                   .serializeResult = Detail::serializeRenderingSegmentStatesSnapshotResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<GetRenderingSegmentsOverviewMessage>{
                   .messageId = GetRenderingSegmentsOverviewMessage::MessageId,
                   .messageSchema = GetRenderingSegmentsOverviewMessage::JsonSchema,
                   .responseSchema = renderingSegmentsOverviewSnapshotSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetRenderingSegmentsOverviewMessage::MessageId,
                       {Control::makeHttpGetTransportBinding("/rendering/segments/overview")}, true),
                   .invoke = [&renderingManager](GetRenderingSegmentsOverviewMessage&& message,
                                                 const MessageContext& context)
                       -> MessageDispatchResult<RenderingSegmentsOverviewSnapshot>
                   {
                       return Detail::handleGetRenderingSegmentsOverviewMessage(renderingManager, std::move(message),
                                                                                context);
                   },
                   .deserializePayload = {},
                   .serializeResult = Detail::serializeRenderingSegmentsOverviewSnapshotResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PostRenderingSegmentsMessage>{
                   .messageId = PostRenderingSegmentsMessage::MessageId,
                   .messageSchema = PostRenderingSegmentsMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PostRenderingSegmentsMessage::MessageId,
                       {Control::makeHttpPostTransportBinding("/rendering/segments")}),
                   .invoke = [&renderingManager](PostRenderingSegmentsMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handlePostRenderingSegmentsMessage(renderingManager, std::move(message), context);
                   },
                   .deserializePayload = Detail::parsePostRenderingSegmentsMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<DeleteRenderingSegmentDefinitionMessage>{
                   .messageId = DeleteRenderingSegmentDefinitionMessage::MessageId,
                   .messageSchema = DeleteRenderingSegmentDefinitionMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       DeleteRenderingSegmentDefinitionMessage::MessageId,
                       {Control::makeHttpDeleteTransportBinding(
                           "/rendering/segment-definition",
                           {Control::makeTransportBindingParameter("query", "segmentKey", "segmentKey")})}),
                   .invoke = [&renderingManager](
                                 DeleteRenderingSegmentDefinitionMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handleDeleteRenderingSegmentDefinitionMessage(renderingManager,
                                                                                    std::move(message), context);
                   },
                   .deserializePayload = Detail::parseDeleteRenderingSegmentDefinitionMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PutRenderingSegmentStateMessage>{
                   .messageId = PutRenderingSegmentStateMessage::MessageId,
                   .messageSchema = PutRenderingSegmentStateMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PutRenderingSegmentStateMessage::MessageId,
                       {Control::makeHttpPutTransportBinding("/rendering/segment-state/upsert")}),
                   .invoke = [&renderingManager](
                                 PutRenderingSegmentStateMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handlePutRenderingSegmentStateMessage(renderingManager, std::move(message),
                                                                            context);
                   },
                   .deserializePayload = Detail::parsePutRenderingSegmentStateMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<DeleteRenderingSegmentStateMessage>{
                   .messageId = DeleteRenderingSegmentStateMessage::MessageId,
                   .messageSchema = DeleteRenderingSegmentStateMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       DeleteRenderingSegmentStateMessage::MessageId,
                       {Control::makeHttpDeleteTransportBinding(
                           "/rendering/segment-state",
                           {Control::makeTransportBindingParameter("query", "segmentKey", "segmentKey")})}),
                   .invoke = [&renderingManager](
                                 DeleteRenderingSegmentStateMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handleDeleteRenderingSegmentStateMessage(renderingManager, std::move(message),
                                                                               context);
                   },
                   .deserializePayload = Detail::parseDeleteRenderingSegmentStateMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PutRenderingSegmentStateRenderModeMessage>{
                   .messageId = PutRenderingSegmentStateRenderModeMessage::MessageId,
                   .messageSchema = PutRenderingSegmentStateRenderModeMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PutRenderingSegmentStateRenderModeMessage::MessageId,
                       {Control::makeHttpPutTransportBinding("/rendering/segment-state/render-mode")}),
                   .invoke = [&renderingManager](
                                 PutRenderingSegmentStateRenderModeMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handlePutRenderingSegmentStateRenderModeMessage(renderingManager,
                                                                                      std::move(message), context);
                   },
                   .deserializePayload = Detail::parsePutRenderingSegmentStateRenderModeMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PutRenderingSegmentStateEnabledMessage>{
                   .messageId = PutRenderingSegmentStateEnabledMessage::MessageId,
                   .messageSchema = PutRenderingSegmentStateEnabledMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PutRenderingSegmentStateEnabledMessage::MessageId,
                       {Control::makeHttpPutTransportBinding("/rendering/segment-state/enabled")}),
                   .invoke = [&renderingManager](
                                 PutRenderingSegmentStateEnabledMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handlePutRenderingSegmentStateEnabledMessage(renderingManager, std::move(message),
                                                                                   context);
                   },
                   .deserializePayload = Detail::parsePutRenderingSegmentStateEnabledMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PutRenderingSegmentStatePaletteMessage>{
                   .messageId = PutRenderingSegmentStatePaletteMessage::MessageId,
                   .messageSchema = PutRenderingSegmentStatePaletteMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PutRenderingSegmentStatePaletteMessage::MessageId,
                       {Control::makeHttpPutTransportBinding("/rendering/segment-state/palette")}),
                   .invoke = [&renderingManager](
                                 PutRenderingSegmentStatePaletteMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handlePutRenderingSegmentStatePaletteMessage(renderingManager, std::move(message),
                                                                                   context);
                   },
                   .deserializePayload = Detail::parsePutRenderingSegmentStatePaletteMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PutRenderingSegmentStateEffectStageMessage>{
                   .messageId = PutRenderingSegmentStateEffectStageMessage::MessageId,
                   .messageSchema = PutRenderingSegmentStateEffectStageMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PutRenderingSegmentStateEffectStageMessage::MessageId,
                       {Control::makeHttpPutTransportBinding("/rendering/segment-state/effect-stage/set")}),
                   .invoke = [&renderingManager](
                                 PutRenderingSegmentStateEffectStageMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handlePutRenderingSegmentStateEffectStageMessage(renderingManager,
                                                                                       std::move(message), context);
                   },
                   .deserializePayload = Detail::parsePutRenderingSegmentStateEffectStageMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<DeleteRenderingSegmentStateEffectStageMessage>{
                   .messageId = DeleteRenderingSegmentStateEffectStageMessage::MessageId,
                   .messageSchema = DeleteRenderingSegmentStateEffectStageMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       DeleteRenderingSegmentStateEffectStageMessage::MessageId,
                       {Control::makeHttpDeleteTransportBinding(
                           "/rendering/segment-state/effect-stage",
                           {Control::makeTransportBindingParameter("query", "segmentKey", "segmentKey"),
                            Control::makeTransportBindingParameter("query", "stageIndex", "stageIndex")})}),
                   .invoke = [&renderingManager](
                                 DeleteRenderingSegmentStateEffectStageMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handleDeleteRenderingSegmentStateEffectStageMessage(renderingManager,
                                                                                          std::move(message), context);
                   },
                   .deserializePayload = Detail::parseDeleteRenderingSegmentStateEffectStageMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PutRenderingSegmentStateEffectStagesMessage>{
                   .messageId = PutRenderingSegmentStateEffectStagesMessage::MessageId,
                   .messageSchema = PutRenderingSegmentStateEffectStagesMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PutRenderingSegmentStateEffectStagesMessage::MessageId,
                       {Control::makeHttpPutTransportBinding("/rendering/segment-state/effect-stages")}),
                   .invoke = [&renderingManager](
                                 PutRenderingSegmentStateEffectStagesMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handlePutRenderingSegmentStateEffectStagesMessage(renderingManager,
                                                                                        std::move(message), context);
                   },
                   .deserializePayload = Detail::parsePutRenderingSegmentStateEffectStagesMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PutRenderingSegmentStateDisplayMessage>{
                   .messageId = PutRenderingSegmentStateDisplayMessage::MessageId,
                   .messageSchema = PutRenderingSegmentStateDisplayMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PutRenderingSegmentStateDisplayMessage::MessageId,
                       {Control::makeHttpPutTransportBinding("/rendering/segment-state/display")}),
                   .invoke = [&renderingManager](
                                 PutRenderingSegmentStateDisplayMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingMutationResponse>
                   {
                       return Detail::handlePutRenderingSegmentStateDisplayMessage(renderingManager, std::move(message),
                                                                                   context);
                   },
                   .deserializePayload = Detail::parsePutRenderingSegmentStateDisplayMessage,
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PostRenderingApplyMessage>{
                   .messageId = PostRenderingApplyMessage::MessageId,
                   .messageSchema = PostRenderingApplyMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PostRenderingApplyMessage::MessageId,
                       {Control::makeHttpPostTransportBinding("/rendering/apply")}),
                   .invoke = [&renderingManager](PostRenderingApplyMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<RenderingMutationResponse>
                   { return Detail::handlePostRenderingApplyMessage(renderingManager, std::move(message), context); },
                   .deserializePayload = [](JsonObjectConst, const MessageContext&)
                       -> std::expected<PostRenderingApplyMessage, MessageDispatchError>
                   { return PostRenderingApplyMessage{}; },
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<PostRenderingDiscardMessage>{
                   .messageId = PostRenderingDiscardMessage::MessageId,
                   .messageSchema = PostRenderingDiscardMessage::JsonSchema,
                   .responseSchema = RenderingMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PostRenderingDiscardMessage::MessageId,
                       {Control::makeHttpPostTransportBinding("/rendering/discard")}),
                   .invoke = [&renderingManager](PostRenderingDiscardMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<RenderingMutationResponse>
                   { return Detail::handlePostRenderingDiscardMessage(renderingManager, std::move(message), context); },
                   .deserializePayload = [](JsonObjectConst, const MessageContext&)
                       -> std::expected<PostRenderingDiscardMessage, MessageDispatchError>
                   { return PostRenderingDiscardMessage{}; },
                   .serializeResult = Detail::serializeRenderingMutationResponseResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<GetRenderingOutputMessage>{
                   .messageId = GetRenderingOutputMessage::MessageId,
                   .messageSchema = GetRenderingOutputMessage::JsonSchema,
                   .responseSchema = renderingOutputSnapshotSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetRenderingOutputMessage::MessageId,
                       {Control::makeHttpGetTransportBinding(
                           "/rendering/output/item",
                           {Control::makeTransportBindingParameter("query", "outputKey", "outputKey")})}),
                   .invoke = [&renderingManager](GetRenderingOutputMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<RenderingOutputSnapshot>
                   { return Detail::handleGetRenderingOutputMessage(renderingManager, std::move(message), context); },
                   .deserializePayload = Detail::parseGetRenderingOutputMessage,
                   .serializeResult = Detail::serializeRenderingOutputSnapshotResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<GetRenderingSegmentDefinitionMessage>{
                   .messageId = GetRenderingSegmentDefinitionMessage::MessageId,
                   .messageSchema = GetRenderingSegmentDefinitionMessage::JsonSchema,
                   .responseSchema = RenderingSegmentDefinitionSnapshot::JsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetRenderingSegmentDefinitionMessage::MessageId,
                       {Control::makeHttpGetTransportBinding(
                           "/rendering/segment-definition/item",
                           {Control::makeTransportBindingParameter("query", "segmentKey", "segmentKey")})}),
                   .invoke = [&renderingManager](GetRenderingSegmentDefinitionMessage&& message,
                                                 const MessageContext& context)
                       -> MessageDispatchResult<RenderingSegmentDefinitionSnapshot>
                   {
                       return Detail::handleGetRenderingSegmentDefinitionMessage(renderingManager, std::move(message),
                                                                                 context);
                   },
                   .deserializePayload = Detail::parseGetRenderingSegmentDefinitionMessage,
                   .serializeResult = Detail::serializeRenderingSegmentDefinitionSnapshotResult,
               }) &&
           messageBus.registerHandler(
               Detail::RenderingOwner,
               HandlerRegistration<GetRenderingSegmentStateMessage>{
                   .messageId = GetRenderingSegmentStateMessage::MessageId,
                   .messageSchema = GetRenderingSegmentStateMessage::JsonSchema,
                   .responseSchema = RenderingSegmentStateSnapshot::JsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetRenderingSegmentStateMessage::MessageId,
                       {Control::makeHttpGetTransportBinding(
                           "/rendering/segment-state/item",
                           {Control::makeTransportBindingParameter("query", "segmentKey", "segmentKey")})}),
                   .invoke = [&renderingManager](
                                 GetRenderingSegmentStateMessage&& message,
                                 const MessageContext& context) -> MessageDispatchResult<RenderingSegmentStateSnapshot>
                   {
                       return Detail::handleGetRenderingSegmentStateMessage(renderingManager, std::move(message),
                                                                            context);
                   },
                   .deserializePayload = Detail::parseGetRenderingSegmentStateMessage,
                   .serializeResult = Detail::serializeRenderingSegmentStateSnapshotResult,
               });
}

} // namespace PicoLED::MsgBus::Rendering