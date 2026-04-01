#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ColorTypes.h"
#include "config/RenderingConfigs.h"
#include "msgbus/rendering/RenderingJsonSupport.h"
#include "render/OutputJson.h"
#include "util/Json.h"

namespace PicoLED::MsgBus::Rendering
{

struct RenderingMutationResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::optional<uint32_t> previousStateVersion = std::nullopt;
};

inline constexpr std::string_view RenderingMutationResponseJsonSchema =
    R"json({"type":"object","required":["schemaVersion","stateVersion"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"previousStateVersion":{"type":"integer"}}})json";

[[nodiscard]] inline JsonDocument serializeRenderingMutationResponse(const RenderingMutationResponse& response)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = response.schemaVersion;
    json["stateVersion"] = response.stateVersion;
    writeOptional(json, "previousStateVersion", response.previousStateVersion);
    return document;
}

[[nodiscard]] inline RenderingMutationResponse parseRenderingMutationResponse(const JsonObjectConst& json)
{
    return RenderingMutationResponse{
        .schemaVersion = json["schemaVersion"] | 1U,
        .stateVersion = json["stateVersion"] | 0U,
        .previousStateVersion = json["previousStateVersion"].isNull()
                                    ? std::nullopt
                                    : std::optional<uint32_t>(json["previousStateVersion"] | 0U),
    };
}

struct RenderingOutputSnapshot
{
    static constexpr std::string_view JsonSchema = "{}";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    OutputDefinition output;
};

[[nodiscard]] inline JsonDocument serializeRenderingOutputSnapshot(const RenderingOutputSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;

    JsonObject outputJsonObject = json["output"].to<JsonObject>();
    outputJsonObject.set(outputJson(snapshot.output));
    return document;
}

[[nodiscard]] inline RenderingOutputSnapshot parseRenderingOutputSnapshot(const JsonObjectConst& json)
{
    return RenderingOutputSnapshot{
        .schemaVersion = json["schemaVersion"] | 1U,
        .stateVersion = json["stateVersion"] | 0U,
        .output = OutputDefinition(json["output"].as<JsonObjectConst>()),
    };
}

struct RenderingOutputsSnapshot
{
    static constexpr std::string_view JsonSchema = "{}";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<OutputDefinition> outputs{};
};

[[nodiscard]] inline JsonDocument serializeRenderingOutputsSnapshot(const RenderingOutputsSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;

    JsonArray outputsJson = json["outputs"].to<JsonArray>();
    for (const OutputDefinition& output : snapshot.outputs)
    {
        JsonObject outputJsonObject = outputsJson.add<JsonObject>();
        outputJsonObject.set(outputJson(output));
    }

    return document;
}

[[nodiscard]] inline RenderingOutputsSnapshot parseRenderingOutputsSnapshot(const JsonObjectConst& json)
{
    RenderingOutputsSnapshot snapshot{
        .schemaVersion = json["schemaVersion"] | 1U,
        .stateVersion = json["stateVersion"] | 0U,
    };

    for (JsonVariantConst outputValue : json["outputs"].as<JsonArrayConst>())
    {
        snapshot.outputs.emplace_back(outputValue.as<JsonObjectConst>());
    }

    return snapshot;
}

struct RenderingOutputTypeCapability
{
    std::string type;
    std::string description;
    JsonDocument configSchema{};
    std::vector<std::string> resourceHints{};

    RenderingOutputTypeCapability() = default;

    RenderingOutputTypeCapability(const RenderingOutputTypeCapability& other)
        : type(other.type), description(other.description), resourceHints(other.resourceHints)
    {
        configSchema.set(other.configSchema.as<JsonVariantConst>());
    }

    RenderingOutputTypeCapability& operator=(const RenderingOutputTypeCapability& other)
    {
        if (this != &other)
        {
            type = other.type;
            description = other.description;
            resourceHints = other.resourceHints;
            configSchema.clear();
            configSchema.set(other.configSchema.as<JsonVariantConst>());
        }

        return *this;
    }

    RenderingOutputTypeCapability(RenderingOutputTypeCapability&&) noexcept = default;
    RenderingOutputTypeCapability& operator=(RenderingOutputTypeCapability&&) noexcept = default;
};

struct RenderingOutputCapabilitiesSnapshot
{
    static constexpr std::string_view JsonSchema = "{}";

    uint32_t schemaVersion = 1;
    uint32_t capabilityVersion = 1;
    std::vector<RenderingOutputTypeCapability> capabilities{};
};

[[nodiscard]] inline JsonDocument
serializeRenderingOutputCapabilitiesSnapshot(const RenderingOutputCapabilitiesSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["capabilityVersion"] = snapshot.capabilityVersion;

    JsonArray capabilitiesJson = json["capabilities"].to<JsonArray>();
    for (const RenderingOutputTypeCapability& capability : snapshot.capabilities)
    {
        JsonObject capabilityJson = capabilitiesJson.add<JsonObject>();
        capabilityJson["type"] = capability.type;
        capabilityJson["description"] = capability.description;

        JsonObject configSchemaJson = capabilityJson["configSchema"].to<JsonObject>();
        configSchemaJson.set(capability.configSchema.as<JsonVariantConst>());

        JsonArray resourceHintsJson = capabilityJson["resourceHints"].to<JsonArray>();
        for (const std::string& resourceHint : capability.resourceHints)
        {
            resourceHintsJson.add(resourceHint);
        }
    }

    return document;
}

[[nodiscard]] inline RenderingOutputCapabilitiesSnapshot
parseRenderingOutputCapabilitiesSnapshot(const JsonObjectConst& json)
{
    RenderingOutputCapabilitiesSnapshot snapshot{
        .schemaVersion = json["schemaVersion"] | 1U,
        .capabilityVersion = json["capabilityVersion"] | 1U,
    };

    for (JsonVariantConst capabilityValue : json["capabilities"].as<JsonArrayConst>())
    {
        const JsonObjectConst capabilityJson = capabilityValue.as<JsonObjectConst>();
        RenderingOutputTypeCapability capability;
        capability.type = capabilityJson["type"] | "";
        capability.description = capabilityJson["description"] | "";
        capability.configSchema.set(capabilityJson["configSchema"].as<JsonVariantConst>());

        for (JsonVariantConst resourceHintValue : capabilityJson["resourceHints"].as<JsonArrayConst>())
        {
            capability.resourceHints.push_back(resourceHintValue.as<std::string>());
        }

        snapshot.capabilities.push_back(std::move(capability));
    }

    return snapshot;
}

struct RenderingSegmentDefinitionSnapshot
{
    static constexpr std::string_view JsonSchema = Detail::SegmentDefinitionReadModelSchema;

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SegmentDefinitionConfig segment;
};

[[nodiscard]] inline JsonDocument
serializeRenderingSegmentDefinitionSnapshot(const RenderingSegmentDefinitionSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;

    JsonObject segmentJson = json["segment"].to<JsonObject>();
    Detail::writeSegmentDefinitionConfig(segmentJson, snapshot.segment);
    return document;
}

[[nodiscard]] inline RenderingSegmentDefinitionSnapshot
parseRenderingSegmentDefinitionSnapshot(const JsonObjectConst& json)
{
    return RenderingSegmentDefinitionSnapshot{
        .schemaVersion = json["schemaVersion"] | 1U,
        .stateVersion = json["stateVersion"] | 0U,
        .segment = Detail::parseSegmentDefinitionConfig(json["segment"].as<JsonObjectConst>()),
    };
}

struct RenderingSegmentStateSnapshot
{
    static constexpr std::string_view JsonSchema = Detail::SegmentRenderStateReadModelSchema;

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SegmentRenderStateConfig segment;
};

[[nodiscard]] inline JsonDocument serializeRenderingSegmentStateSnapshot(const RenderingSegmentStateSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;

    JsonObject segmentJson = json["segment"].to<JsonObject>();
    Detail::writeSegmentRenderStateConfig(segmentJson, snapshot.segment);
    return document;
}

[[nodiscard]] inline RenderingSegmentStateSnapshot parseRenderingSegmentStateSnapshot(const JsonObjectConst& json)
{
    return RenderingSegmentStateSnapshot{
        .schemaVersion = json["schemaVersion"] | 1U,
        .stateVersion = json["stateVersion"] | 0U,
        .segment = Detail::parseSegmentRenderStateConfig(json["segment"].as<JsonObjectConst>()),
    };
}

struct RenderingSegmentStatesSnapshot
{
    static constexpr std::string_view JsonSchema = "{}";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<SegmentRenderStateConfig> segments{};
};

[[nodiscard]] inline JsonDocument serializeRenderingSegmentStatesSnapshot(const RenderingSegmentStatesSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;

    JsonArray segmentsJson = json["segments"].to<JsonArray>();
    for (const SegmentRenderStateConfig& segment : snapshot.segments)
    {
        JsonObject segmentJson = segmentsJson.add<JsonObject>();
        Detail::writeSegmentRenderStateConfig(segmentJson, segment);
    }

    return document;
}

[[nodiscard]] inline RenderingSegmentStatesSnapshot parseRenderingSegmentStatesSnapshot(const JsonObjectConst& json)
{
    RenderingSegmentStatesSnapshot snapshot{
        .schemaVersion = json["schemaVersion"] | 1U,
        .stateVersion = json["stateVersion"] | 0U,
    };

    for (JsonVariantConst segmentValue : json["segments"].as<JsonArrayConst>())
    {
        snapshot.segments.push_back(Detail::parseSegmentRenderStateConfig(segmentValue.as<JsonObjectConst>()));
    }

    return snapshot;
}

struct RenderingSegmentOverviewEntry
{
    SegmentDefinitionConfig segment;
    bool active = false;
    std::optional<SegmentRenderStateConfig> activeState = std::nullopt;
};

struct RenderingSegmentsOverviewSnapshot
{
    static constexpr std::string_view JsonSchema = "{}";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<RenderingSegmentOverviewEntry> segments{};
};

[[nodiscard]] inline JsonDocument
serializeRenderingSegmentsOverviewSnapshot(const RenderingSegmentsOverviewSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;

    JsonArray segmentsJson = json["segments"].to<JsonArray>();
    for (const RenderingSegmentOverviewEntry& entry : snapshot.segments)
    {
        JsonObject entryJson = segmentsJson.add<JsonObject>();
        JsonObject segmentJson = entryJson["segment"].to<JsonObject>();
        Detail::writeSegmentDefinitionConfig(segmentJson, entry.segment);
        entryJson["active"] = entry.active;

        if (entry.activeState.has_value())
        {
            JsonObject activeStateJson = entryJson["activeState"].to<JsonObject>();
            Detail::writeSegmentRenderStateConfig(activeStateJson, *entry.activeState);
        }
    }

    return document;
}

[[nodiscard]] inline RenderingSegmentsOverviewSnapshot
parseRenderingSegmentsOverviewSnapshot(const JsonObjectConst& json)
{
    RenderingSegmentsOverviewSnapshot snapshot{
        .schemaVersion = json["schemaVersion"] | 1U,
        .stateVersion = json["stateVersion"] | 0U,
    };

    for (JsonVariantConst segmentValue : json["segments"].as<JsonArrayConst>())
    {
        const JsonObjectConst entryJson = segmentValue.as<JsonObjectConst>();
        RenderingSegmentOverviewEntry entry;
        entry.segment = Detail::parseSegmentDefinitionConfig(entryJson["segment"].as<JsonObjectConst>());
        entry.active = entryJson["active"] | false;
        if (!entryJson["activeState"].isNull())
        {
            entry.activeState = Detail::parseSegmentRenderStateConfig(entryJson["activeState"].as<JsonObjectConst>());
        }

        snapshot.segments.push_back(std::move(entry));
    }

    return snapshot;
}

namespace Detail
{

using ::PicoLED::MsgBus::Detail::StaticSchemaString;

inline constexpr auto PostRenderingOutputsMessageJsonSchema =
    StaticSchemaString{R"json({"type":"object","required":["output"],"properties":{"output":{"type":"object"}}})json"};

inline constexpr auto PostRenderingSegmentsMessageJsonSchema =
    StaticSchemaString{R"json({"type":"object","required":["segment"],"properties":{"segment":)json"} +
    SegmentDefinitionConfigSchema + StaticSchemaString{R"json(}})json"};

inline constexpr std::string_view DeleteRenderingOutputMessageJsonSchema =
    R"json({"type":"object","required":["outputKey"],"properties":{"outputKey":{"type":"string"}}})json";

inline constexpr std::string_view DeleteRenderingSegmentDefinitionMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";

inline constexpr std::string_view PutRenderingSegmentStateMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";

inline constexpr std::string_view DeleteRenderingSegmentStateMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";

inline constexpr std::string_view PutRenderingSegmentStateRenderModeMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey","renderMode"],"properties":{"segmentKey":{"type":"string"},"renderMode":{"type":"string","enum":["off","effect","external"]}}})json";

inline constexpr std::string_view PutRenderingSegmentStateEnabledMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey","enabled"],"properties":{"segmentKey":{"type":"string"},"enabled":{"type":"boolean"}}})json";

inline constexpr std::string_view PutRenderingSegmentStatePaletteMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey","paletteSource"],"properties":{"segmentKey":{"type":"string"},"paletteSource":{"type":"string"},"paletteParameters":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}})json";

inline constexpr std::string_view PutRenderingSegmentStateEffectStageMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey","stageIndex","effectStage"],"properties":{"segmentKey":{"type":"string"},"stageIndex":{"type":"integer","minimum":0},"effectStage":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}})json";

inline constexpr std::string_view DeleteRenderingSegmentStateEffectStageMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey","stageIndex"],"properties":{"segmentKey":{"type":"string"},"stageIndex":{"type":"integer","minimum":0}}})json";

inline constexpr std::string_view PutRenderingSegmentStateEffectStagesMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey","effectStages"],"properties":{"segmentKey":{"type":"string"},"effectStages":{"type":"array","items":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}}})json";

inline constexpr std::string_view PutRenderingSegmentStateDisplayMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey","colors"],"properties":{"segmentKey":{"type":"string"},"colors":{"type":"string","description":"Encoded display colors in the form <component-order><bit-depth>:<base64>, for example rgb8:..., gbr16:..., or rgbcw8:.... Component order may use r, g, b, c, and w once each. 16-bit component values are big-endian."}}})json";

inline constexpr std::string_view GetRenderingOutputMessageJsonSchema =
    R"json({"type":"object","required":["outputKey"],"properties":{"outputKey":{"type":"string"}}})json";

inline constexpr std::string_view GetRenderingOutputsMessageJsonSchema{};

inline constexpr std::string_view GetRenderingOutputCapabilitiesMessageJsonSchema{};

inline constexpr std::string_view GetRenderingSegmentDefinitionMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";

inline constexpr std::string_view GetRenderingSegmentStateMessageJsonSchema =
    R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";

inline constexpr std::string_view GetRenderingSegmentStatesMessageJsonSchema{};

inline constexpr std::string_view GetRenderingSegmentsOverviewMessageJsonSchema{};

inline constexpr std::string_view PostRenderingApplyMessageJsonSchema = R"json({"type":"object","properties":{}})json";

inline constexpr std::string_view PostRenderingDiscardMessageJsonSchema =
    R"json({"type":"object","properties":{}})json";

} // namespace Detail

struct PostRenderingOutputsMessage
{
    static constexpr std::string_view MessageId = "rendering.output.add";
    static constexpr std::string_view JsonSchema = Detail::PostRenderingOutputsMessageJsonSchema;

    using Result = RenderingMutationResponse;

    OutputDefinition output;
};

struct DeleteRenderingOutputMessage
{
    static constexpr std::string_view MessageId = "rendering.output.remove";
    static constexpr std::string_view JsonSchema = Detail::DeleteRenderingOutputMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string outputKey;
};

struct PostRenderingSegmentsMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-definition.add";
    static constexpr std::string_view JsonSchema = Detail::PostRenderingSegmentsMessageJsonSchema;

    using Result = RenderingMutationResponse;

    SegmentDefinitionConfig segment;
};

struct DeleteRenderingSegmentDefinitionMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-definition.remove";
    static constexpr std::string_view JsonSchema = Detail::DeleteRenderingSegmentDefinitionMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
};

struct PutRenderingSegmentStateMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.upsert";
    static constexpr std::string_view JsonSchema = Detail::PutRenderingSegmentStateMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
};

struct DeleteRenderingSegmentStateMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.remove";
    static constexpr std::string_view JsonSchema = Detail::DeleteRenderingSegmentStateMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
};

struct PutRenderingSegmentStateRenderModeMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.render-mode.set";
    static constexpr std::string_view JsonSchema = Detail::PutRenderingSegmentStateRenderModeMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
    std::string renderMode;
};

struct PutRenderingSegmentStateEnabledMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.enabled.set";
    static constexpr std::string_view JsonSchema = Detail::PutRenderingSegmentStateEnabledMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
    bool enabled = true;
};

struct PutRenderingSegmentStatePaletteMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.palette.set";
    static constexpr std::string_view JsonSchema = Detail::PutRenderingSegmentStatePaletteMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
    std::string paletteSource;
    std::vector<RenderPaletteParameterConfig> paletteParameters;
};

struct PutRenderingSegmentStateEffectStageMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.effect-stage.set";
    static constexpr std::string_view JsonSchema = Detail::PutRenderingSegmentStateEffectStageMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
    uint32_t stageIndex = 0;
    RenderEffectStageConfig effectStage;
};

struct DeleteRenderingSegmentStateEffectStageMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.effect-stage.remove";
    static constexpr std::string_view JsonSchema = Detail::DeleteRenderingSegmentStateEffectStageMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
    uint32_t stageIndex = 0;
};

struct PutRenderingSegmentStateEffectStagesMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.effect-stages.set";
    static constexpr std::string_view JsonSchema = Detail::PutRenderingSegmentStateEffectStagesMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
    std::vector<RenderEffectStageConfig> effectStages;
};

struct PutRenderingSegmentStateDisplayMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.display.set";
    static constexpr std::string_view JsonSchema = Detail::PutRenderingSegmentStateDisplayMessageJsonSchema;

    using Result = RenderingMutationResponse;

    std::string segmentKey;
    std::vector<Color> colors;
};

struct PostRenderingApplyMessage
{
    static constexpr std::string_view MessageId = "rendering.apply";
    static constexpr std::string_view JsonSchema = Detail::PostRenderingApplyMessageJsonSchema;

    using Result = RenderingMutationResponse;
};

struct PostRenderingDiscardMessage
{
    static constexpr std::string_view MessageId = "rendering.discard";
    static constexpr std::string_view JsonSchema = Detail::PostRenderingDiscardMessageJsonSchema;

    using Result = RenderingMutationResponse;
};

struct GetRenderingOutputMessage
{
    static constexpr std::string_view MessageId = "rendering.output.get";
    static constexpr std::string_view JsonSchema = Detail::GetRenderingOutputMessageJsonSchema;

    using Result = RenderingOutputSnapshot;

    std::string outputKey;
};

struct GetRenderingOutputsMessage
{
    static constexpr std::string_view MessageId = "rendering.outputs.get";
    static constexpr std::string_view JsonSchema = Detail::GetRenderingOutputsMessageJsonSchema;

    using Result = RenderingOutputsSnapshot;
};

struct GetRenderingOutputCapabilitiesMessage
{
    static constexpr std::string_view MessageId = "rendering.output-capabilities.get";
    static constexpr std::string_view JsonSchema = Detail::GetRenderingOutputCapabilitiesMessageJsonSchema;

    using Result = RenderingOutputCapabilitiesSnapshot;
};

struct GetRenderingSegmentDefinitionMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-definition.get";
    static constexpr std::string_view JsonSchema = Detail::GetRenderingSegmentDefinitionMessageJsonSchema;

    using Result = RenderingSegmentDefinitionSnapshot;

    std::string segmentKey;
};

struct GetRenderingSegmentStateMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-state.get";
    static constexpr std::string_view JsonSchema = Detail::GetRenderingSegmentStateMessageJsonSchema;

    using Result = RenderingSegmentStateSnapshot;

    std::string segmentKey;
};

struct GetRenderingSegmentStatesMessage
{
    static constexpr std::string_view MessageId = "rendering.segment-states.get";
    static constexpr std::string_view JsonSchema = Detail::GetRenderingSegmentStatesMessageJsonSchema;

    using Result = RenderingSegmentStatesSnapshot;
};

struct GetRenderingSegmentsOverviewMessage
{
    static constexpr std::string_view MessageId = "rendering.segments.overview.get";
    static constexpr std::string_view JsonSchema = Detail::GetRenderingSegmentsOverviewMessageJsonSchema;

    using Result = RenderingSegmentsOverviewSnapshot;
};

} // namespace PicoLED::MsgBus::Rendering