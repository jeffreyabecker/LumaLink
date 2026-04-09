#include "modules/http/firmware/RenderingService.h"

#include <algorithm>
#include <initializer_list>

#include "render/OutputJson.h"
#include "render/RenderingJsonSupport.h"
#include "util/Json.h"

namespace lumalink::module::http
{

namespace
{

[[nodiscard]] bool rangesOverlap(uint32_t firstStart, uint32_t firstLength, uint32_t secondStart, uint32_t secondLength)
{
    const uint64_t firstEnd = static_cast<uint64_t>(firstStart) + firstLength;
    const uint64_t secondEnd = static_cast<uint64_t>(secondStart) + secondLength;
    return static_cast<uint64_t>(firstStart) < secondEnd && static_cast<uint64_t>(secondStart) < firstEnd;
}

[[nodiscard]] bool hasOverlappingRun(std::span<const SegmentRunConfig> existingRuns, const SegmentRunConfig& run)
{
    for (const SegmentRunConfig& existing : existingRuns)
    {
        if (existing.outputKey != run.outputKey)
        {
            continue;
        }

        if (rangesOverlap(existing.physicalStart, existing.physicalLength, run.physicalStart, run.physicalLength))
        {
            return true;
        }
    }

    return false;
}

[[nodiscard]] const OutputDefinition* findOutputByKey(const RenderingManager& renderingManager,
                                                      std::string_view outputKey)
{
    const auto iterator =
        std::find_if(renderingManager.outputsConfig().outputs.begin(), renderingManager.outputsConfig().outputs.end(),
                     [outputKey](const OutputDefinition& output) { return lumalink::outputKey(output) == outputKey; });
    if (iterator == renderingManager.outputsConfig().outputs.end())
    {
        return nullptr;
    }

    return &(*iterator);
}
[[nodiscard]] uint32_t outputPhysicalLength(const OutputDefinition& output)
{
    return outputJson(output)[rendering_json::Detail::OutputJsonKeys::Length] | 0U;
}

[[nodiscard]] bool segmentDefinitionReferencesKnownOutputs(const RenderingManager& renderingManager,
                                                           const SegmentDefinitionConfig& definition)
{
    return std::all_of(definition.runs.begin(), definition.runs.end(),
                       [&renderingManager](const SegmentRunConfig& run)
                       {
                           return !run.outputKey.empty() &&
                                  std::any_of(renderingManager.outputsConfig().outputs.begin(),
                                              renderingManager.outputsConfig().outputs.end(),
                                              [&run](const OutputDefinition& output)
                                              { return lumalink::outputKey(output) == run.outputKey; });
                       });
}

[[nodiscard]] bool segmentDefinitionFitsOutputBounds(const RenderingManager& renderingManager,
                                                     const SegmentDefinitionConfig& definition)
{
    std::vector<SegmentRunConfig> validatedRuns;
    validatedRuns.reserve(definition.runs.size());

    for (const SegmentRunConfig& run : definition.runs)
    {
        const OutputDefinition* output = findOutputByKey(renderingManager, run.outputKey);
        if (output == nullptr)
        {
            return false;
        }

        const uint64_t runEnd = static_cast<uint64_t>(run.physicalStart) + run.physicalLength;
        if (run.physicalLength == 0U || runEnd > outputPhysicalLength(*output))
        {
            return false;
        }

        if (hasOverlappingRun(validatedRuns, run))
        {
            return false;
        }

        validatedRuns.push_back(run);
    }

    return true;
}

[[nodiscard]] RenderingMutationResult mutationResult(RenderingMutationOutcome outcome, uint32_t stateVersion,
                                                     std::optional<uint32_t> previousStateVersion = std::nullopt)
{
    return RenderingMutationResult{
        .outcome = outcome,
        .stateVersion = stateVersion,
        .previousStateVersion = previousStateVersion,
    };
}

} // namespace

RenderingService::RenderingService(RenderingManager& renderingManager, const OutputFactory& outputFactory)
    : renderingManager_(renderingManager), outputFactory_(outputFactory)
{
}

uint32_t RenderingService::effectiveStateVersion() const
{
    return renderingManager_.hasStagedSegments() ? renderingManager_.stagedStateVersion() : renderingManager_.stateVersion();
}

RenderingOutputsView RenderingService::listOutputs() const
{
    return RenderingOutputsView{renderingManager_.stateVersion(), renderingManager_.outputsConfig().outputs};
}

RenderingOutputCapabilitiesView RenderingService::listOutputCapabilities() const
{
    RenderingOutputCapabilitiesView view;
    view.capabilities.reserve(outputFactory_.descriptors().size());
    view.configSchemas.reserve(outputFactory_.descriptors().size());

    for (const OutputTypeDescriptor* descriptor : outputFactory_.descriptors())
    {
        if (descriptor == nullptr)
        {
            continue;
        }

        view.configSchemas.emplace_back();
        JsonObject configSchema = view.configSchemas.back().to<JsonObject>();
        configSchema["type"] = "object";
        configSchema["description"] = std::string(descriptor->description());
        JsonObject properties = configSchema["properties"].to<JsonObject>();
        JsonArray required = configSchema["required"].to<JsonArray>();

        for (const OutputTypePropertyMetadata& property : descriptor->metadata().properties)
        {
            JsonObject propertySchema = properties[std::string(property.key)].to<JsonObject>();

            if (property.schemaOverride.has_value())
            {
                JsonDocument overrideSchema;
                if (deserializeJson(overrideSchema, *property.schemaOverride) == DeserializationError::Ok)
                {
                    propertySchema.set(overrideSchema.as<JsonVariantConst>());
                }
            }

            if (propertySchema.isNull() || propertySchema.size() == 0)
            {
                switch (property.kind)
                {
                    case OutputTypePropertyKind::Boolean:
                        propertySchema["type"] = "boolean";
                        break;
                    case OutputTypePropertyKind::Integer:
                        propertySchema["type"] = "integer";
                        break;
                    case OutputTypePropertyKind::Object:
                        propertySchema["type"] = "object";
                        break;
                    case OutputTypePropertyKind::Array:
                        propertySchema["type"] = "array";
                        break;
                    case OutputTypePropertyKind::String:
                    default:
                        propertySchema["type"] = "string";
                        break;
                }
            }

            if (property.title.has_value())
            {
                propertySchema["title"] = *property.title;
            }

            if (property.description.has_value())
            {
                propertySchema["description"] = *property.description;
            }

            if (property.minimum.has_value())
            {
                propertySchema["minimum"] = *property.minimum;
            }

            if (property.maximum.has_value())
            {
                propertySchema["maximum"] = *property.maximum;
            }

            if (!property.enumValues.empty())
            {
                JsonArray values = propertySchema["enum"].to<JsonArray>();
                for (const std::string& enumValue : property.enumValues)
                {
                    values.add(enumValue);
                }
            }

            if (property.constValue.has_value())
            {
                propertySchema["const"] = *property.constValue;
            }

            if (property.required)
            {
                required.add(property.key);
            }
        }

        view.capabilities.push_back(OutputCapability{
            .type = std::string(descriptor->type()),
            .description = std::string(descriptor->description()),
            .configSchema = view.configSchemas.back().as<JsonVariantConst>(),
            .resourceHints = descriptor->metadata().resourceHints,
        });
    }

    return view;
}

const OutputDefinition* RenderingService::findOutputDefinition(std::string_view outputKey) const
{
    return findOutputByKey(renderingManager_, outputKey);
}

const SegmentDefinitionConfig* RenderingService::findSegmentDefinitionConfig(std::string_view segmentKey) const
{
    const auto& segments = renderingManager_.segmentConfig().segments;
    const auto iterator = std::find_if(segments.begin(), segments.end(), [segmentKey](const SegmentDefinitionConfig& segment)
                                       { return segment.key == segmentKey; });
    return iterator == segments.end() ? nullptr : &(*iterator);
}

RenderingLookupResult<OutputDefinition> RenderingService::findOutput(std::string_view outputKey) const
{
    const OutputDefinition* output = findOutputDefinition(outputKey);
    return RenderingLookupResult<OutputDefinition>{output == nullptr ? RenderingLookupOutcome::NotFound
                                                                     : RenderingLookupOutcome::Ok,
                                                   renderingManager_.stateVersion(), output};
}

RenderingLookupResult<SegmentDefinitionConfig> RenderingService::findSegmentDefinition(std::string_view segmentKey) const
{
    const SegmentDefinitionConfig* definition = findSegmentDefinitionConfig(segmentKey);
    return RenderingLookupResult<SegmentDefinitionConfig>{definition == nullptr ? RenderingLookupOutcome::NotFound
                                                                                : RenderingLookupOutcome::Ok,
                                                          renderingManager_.stateVersion(), definition};
}

RenderingSegmentDefinitionsView RenderingService::listSegmentDefinitions() const
{
    return RenderingSegmentDefinitionsView{renderingManager_.stateVersion(), renderingManager_.segmentConfig().segments};
}

const ConfiguredRenderSegmentState* RenderingService::findEffectiveSegment(std::string_view segmentKey) const
{
    const std::span<const ConfiguredRenderSegmentState> segments = renderingManager_.effectiveSegments();
    const auto iterator = std::find_if(segments.begin(), segments.end(), [segmentKey](const ConfiguredRenderSegmentState& segment)
                                       { return segment.segmentKey == segmentKey; });
    return iterator == segments.end() ? nullptr : &(*iterator);
}

bool RenderingService::isSegmentKeyAllowed(std::string_view segmentKey) const
{
    if (segmentKey.empty())
    {
        return false;
    }

    if (renderingManager_.segmentConfig().segments.empty())
    {
        return true;
    }

    return findSegmentDefinitionConfig(segmentKey) != nullptr;
}

RenderingMutationResult RenderingService::deleteOutput(std::string_view outputKey) const
{
    if (findOutputDefinition(outputKey) == nullptr)
    {
        return mutationResult(RenderingMutationOutcome::NotFound, renderingManager_.stateVersion());
    }

    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    if (!renderingManager_.removeOutput(outputKey))
    {
        return mutationResult(RenderingMutationOutcome::Conflict, renderingManager_.stateVersion(),
                              previousStateVersion);
    }

    return mutationResult(RenderingMutationOutcome::Deleted, renderingManager_.stateVersion(), previousStateVersion);
}

RenderingMutationResult RenderingService::upsertOutput(OutputDefinition output) const
{
    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    const std::string outputKeyValue(outputKey(output));
    const bool existed = findOutputDefinition(outputKeyValue) != nullptr;
    if (!renderingManager_.addOutput(std::move(output)))
    {
        return mutationResult(RenderingMutationOutcome::Conflict, renderingManager_.stateVersion(),
                              previousStateVersion);
    }

    return mutationResult(existed ? RenderingMutationOutcome::Updated : RenderingMutationOutcome::Created,
                          renderingManager_.stateVersion(), previousStateVersion);
}

RenderingMutationResult RenderingService::deleteSegmentDefinition(std::string_view segmentKey) const
{
    if (findSegmentDefinitionConfig(segmentKey) == nullptr)
    {
        return mutationResult(RenderingMutationOutcome::NotFound, renderingManager_.stateVersion());
    }

    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    if (!renderingManager_.removeSegmentDefinition(segmentKey))
    {
        return mutationResult(RenderingMutationOutcome::Conflict, renderingManager_.stateVersion(),
                              previousStateVersion);
    }

    return mutationResult(RenderingMutationOutcome::Deleted, renderingManager_.stateVersion(), previousStateVersion);
}

RenderingMutationResult RenderingService::upsertSegmentDefinition(SegmentDefinitionConfig segment) const
{
    if (segment.key.empty() || segment.title.empty() ||
        !segmentDefinitionReferencesKnownOutputs(renderingManager_, segment) ||
        !segmentDefinitionFitsOutputBounds(renderingManager_, segment))
    {
        return mutationResult(RenderingMutationOutcome::InvalidRequest, renderingManager_.stateVersion());
    }

    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    const bool existed = findSegmentDefinitionConfig(segment.key) != nullptr;
    if (!renderingManager_.addSegmentDefinition(std::move(segment)))
    {
        return mutationResult(RenderingMutationOutcome::Conflict, renderingManager_.stateVersion(),
                              previousStateVersion);
    }

    return mutationResult(existed ? RenderingMutationOutcome::Updated : RenderingMutationOutcome::Created,
                          renderingManager_.stateVersion(), previousStateVersion);
}

} // namespace lumalink::module::http