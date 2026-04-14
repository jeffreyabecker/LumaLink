#include "modules/effects_core/firmware/api/RenderingService.h"

#include <algorithm>

namespace lumalink::module::http
{

namespace
{

bool rangesOverlap(uint32_t firstStart, uint32_t firstLength, uint32_t secondStart, uint32_t secondLength)
{
    const uint64_t firstEnd = static_cast<uint64_t>(firstStart) + firstLength;
    const uint64_t secondEnd = static_cast<uint64_t>(secondStart) + secondLength;
    return static_cast<uint64_t>(firstStart) < secondEnd && static_cast<uint64_t>(secondStart) < firstEnd;
}

bool hasOverlappingRunWithinSegment(std::span<const SegmentRunConfig> existingRunsInSameSegment,
                                    const SegmentRunConfig& run)
{
    for (const SegmentRunConfig& existing : existingRunsInSameSegment)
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

bool segmentDefinitionHasOverlappingRunsWithinSegment(const SegmentDefinitionConfig& definition)
{
    for (std::size_t index = 0; index < definition.runs.size(); ++index)
    {
        const SegmentRunConfig& run = definition.runs[index];
        if (hasOverlappingRunWithinSegment(std::span<const SegmentRunConfig>{definition.runs.data(), index}, run))
        {
            return true;
        }
    }

    return false;
}

const OutputDefinition* findOutputByKey(const RenderingManager& renderingManager, std::string_view outputKey)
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

uint32_t outputPhysicalLength(const OutputDefinition& output)
{
    return outputLength(output);
}

bool segmentDefinitionReferencesKnownOutputs(const RenderingManager& renderingManager,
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

bool segmentDefinitionFitsOutputBounds(const RenderingManager& renderingManager,
                                       const SegmentDefinitionConfig& definition)
{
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
    }

    return true;
}

RenderingMutationResult mutationResult(RenderingMutationOutcome outcome)
{
    return RenderingMutationResult{.outcome = outcome};
}

} // namespace

RenderingService::RenderingService(RenderingManager& renderingManager, const IDescribeOutputTypes& outputFactory)
    : renderingManager_(renderingManager), outputFactory_(outputFactory)
{
}

RenderingOutputsView RenderingService::listOutputs() const
{
    return RenderingOutputsView{renderingManager_.outputsConfig().outputs};
}

RenderingOutputCapabilitiesView RenderingService::listOutputCapabilities() const
{
    RenderingOutputCapabilitiesView view;
    view.items.reserve(outputFactory_.descriptors().size());
    view.configSchemas.reserve(outputFactory_.descriptors().size());

    for (const OutputTypeDescriptor* descriptor : outputFactory_.descriptors())
    {
        if (descriptor == nullptr)
        {
            continue;
        }

        view.configSchemas.emplace_back();
        JsonVariant configSchema = view.configSchemas.back().to<JsonVariant>();
        (void)descriptor->emitSchema(configSchema);

        view.items.push_back(RenderingOutputCapabilityItem{
            .type = std::string(descriptor->type()),
            .description = std::string(descriptor->description()),
            .configSchemaIndex = view.configSchemas.size() - 1,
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
    const auto iterator =
        std::find_if(segments.begin(), segments.end(),
                     [segmentKey](const SegmentDefinitionConfig& segment) { return segment.key == segmentKey; });
    return iterator == segments.end() ? nullptr : &(*iterator);
}

RenderingLookupResult<OutputDefinition> RenderingService::findOutput(std::string_view outputKey) const
{
    const OutputDefinition* output = findOutputDefinition(outputKey);
    return RenderingLookupResult<OutputDefinition>{output == nullptr ? RenderingLookupOutcome::NotFound
                                                                     : RenderingLookupOutcome::Ok,
                                                   output};
}

RenderingLookupResult<SegmentDefinitionConfig>
RenderingService::findSegmentDefinition(std::string_view segmentKey) const
{
    const SegmentDefinitionConfig* definition = findSegmentDefinitionConfig(segmentKey);
    return RenderingLookupResult<SegmentDefinitionConfig>{definition == nullptr ? RenderingLookupOutcome::NotFound
                                                                                : RenderingLookupOutcome::Ok,
                                                          definition};
}

RenderingSegmentDefinitionsView RenderingService::listSegmentDefinitions() const
{
    return RenderingSegmentDefinitionsView{renderingManager_.segmentConfig().segments};
}

const ConfiguredRenderSegmentState* RenderingService::findConfiguredSegment(std::string_view segmentKey) const
{
    const std::span<const ConfiguredRenderSegmentState> segments = renderingManager_.configuredSegments();
    const auto iterator =
        std::find_if(segments.begin(), segments.end(), [segmentKey](const ConfiguredRenderSegmentState& segment)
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
        return mutationResult(RenderingMutationOutcome::NotFound);
    }

    if (!renderingManager_.removeOutput(outputKey))
    {
        return mutationResult(RenderingMutationOutcome::Conflict);
    }

    return mutationResult(RenderingMutationOutcome::Deleted);
}

RenderingMutationResult RenderingService::upsertOutput(OutputDefinition output) const
{
    const std::string outputKeyValue(outputKey(output));
    const bool existed = findOutputDefinition(outputKeyValue) != nullptr;
    if (!renderingManager_.addOutput(std::move(output)))
    {
        return mutationResult(RenderingMutationOutcome::Conflict);
    }

    return mutationResult(existed ? RenderingMutationOutcome::Updated : RenderingMutationOutcome::Created);
}

RenderingMutationResult RenderingService::deleteSegmentDefinition(std::string_view segmentKey) const
{
    if (findSegmentDefinitionConfig(segmentKey) == nullptr)
    {
        return mutationResult(RenderingMutationOutcome::NotFound);
    }

    if (!renderingManager_.removeSegmentDefinition(segmentKey))
    {
        return mutationResult(RenderingMutationOutcome::Conflict);
    }

    return mutationResult(RenderingMutationOutcome::Deleted);
}

RenderingMutationResult RenderingService::upsertSegmentDefinition(SegmentDefinitionConfig segment) const
{
    if (segment.key.empty() || segment.title.empty() ||
        segmentDefinitionHasOverlappingRunsWithinSegment(segment) ||
        !segmentDefinitionReferencesKnownOutputs(renderingManager_, segment) ||
        !segmentDefinitionFitsOutputBounds(renderingManager_, segment))
    {
        return mutationResult(RenderingMutationOutcome::InvalidRequest);
    }

    const bool existed = findSegmentDefinitionConfig(segment.key) != nullptr;
    if (!renderingManager_.addSegmentDefinition(std::move(segment)))
    {
        return mutationResult(RenderingMutationOutcome::Conflict);
    }

    return mutationResult(existed ? RenderingMutationOutcome::Updated : RenderingMutationOutcome::Created);
}

} // namespace lumalink::module::http