#include "modules/http/firmware/RenderingService.h"

#include <algorithm>

namespace lumalink::module::http
{

namespace
{

std::optional<OutputDefinition> findOutputByKey(const RenderingManager& renderingManager, std::string_view outputKey)
{
    return renderingManager.findOutputByKey(outputKey);
}

bool segmentDefinitionReferencesKnownOutputs(const RenderingManager& renderingManager,
                                             const SegmentDefinition& definition)
{
    return std::all_of(definition.runs.begin(), definition.runs.end(),
                       [&renderingManager](const SegmentRun& run)
                       {
                           return !run.outputKey.empty() && renderingManager.findOutputByKey(run.outputKey).has_value();
                       });
}

bool segmentDefinitionFitsOutputBounds(const RenderingManager& renderingManager,
                                       const SegmentDefinition& definition)
{
    for (const SegmentRun& run : definition.runs)
    {
        const std::optional<OutputDefinition> output = findOutputByKey(renderingManager, run.outputKey);
        if (!output.has_value())
        {
            return false;
        }

        const uint64_t runEnd = static_cast<uint64_t>(run.physicalStart) + run.physicalLength;
        if (run.physicalLength == 0U || runEnd > output->info.length)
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

RenderingService::RenderingService(RenderingManager& renderingManager,
                                   const ICreateRenderingResources& renderingResources)
    : renderingManager_(renderingManager), renderingResources_(renderingResources)
{
}

RenderingOutputsView RenderingService::listOutputs() const
{
    return RenderingOutputsView{renderingManager_.listOutputs()};
}

RenderingOutputCapabilitiesView RenderingService::listOutputCapabilities() const
{
    RenderingOutputCapabilitiesView view;
    view.items.reserve(renderingResources_.descriptors().size());
    view.configSchemas.reserve(renderingResources_.descriptors().size());

    for (const OutputTypeDescriptor* descriptor : renderingResources_.descriptors())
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

std::optional<OutputDefinition> RenderingService::findOutputDefinition(std::string_view outputKey) const
{
    return renderingManager_.findOutputByKey(outputKey);
}

std::optional<SegmentDefinition> RenderingService::findSegmentDefinitionConfig(std::string_view segmentKey) const
{
    return renderingManager_.findSegmentDefinitionByKey(segmentKey);
}

RenderingLookupResult<OutputDefinition> RenderingService::findOutput(std::string_view outputKey) const
{
    const std::optional<OutputDefinition> output = findOutputDefinition(outputKey);
    return RenderingLookupResult<OutputDefinition>{
        output.has_value() ? RenderingLookupOutcome::Ok : RenderingLookupOutcome::NotFound, output};
}

RenderingLookupResult<SegmentDefinition>
RenderingService::findSegmentDefinition(std::string_view segmentKey) const
{
    const std::optional<SegmentDefinition> definition = findSegmentDefinitionConfig(segmentKey);
    return RenderingLookupResult<SegmentDefinition>{
        definition.has_value() ? RenderingLookupOutcome::Ok : RenderingLookupOutcome::NotFound, definition};
}

RenderingSegmentDefinitionsView RenderingService::listSegmentDefinitions() const
{
    return RenderingSegmentDefinitionsView{renderingManager_.listSegmentDefinitions()};
}

std::optional<SegmentRendering> RenderingService::findConfiguredSegment(std::string_view segmentKey) const
{
    return renderingManager_.findConfiguredSegmentByKey(segmentKey);
}

bool RenderingService::isSegmentKeyAllowed(std::string_view segmentKey) const
{
    return renderingManager_.isSegmentKeyAllowed(segmentKey);
}

RenderingMutationResult RenderingService::deleteOutput(std::string_view outputKey) const
{
    if (!findOutputDefinition(outputKey).has_value())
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
    const bool existed = findOutputDefinition(outputKeyValue).has_value();
    if (!renderingManager_.addOutput(std::move(output)))
    {
        return mutationResult(RenderingMutationOutcome::Conflict);
    }

    return mutationResult(existed ? RenderingMutationOutcome::Updated : RenderingMutationOutcome::Created);
}

RenderingMutationResult RenderingService::deleteSegmentDefinition(std::string_view segmentKey) const
{
    if (!findSegmentDefinitionConfig(segmentKey).has_value())
    {
        return mutationResult(RenderingMutationOutcome::NotFound);
    }

    if (!renderingManager_.removeSegmentDefinition(segmentKey))
    {
        return mutationResult(RenderingMutationOutcome::Conflict);
    }

    return mutationResult(RenderingMutationOutcome::Deleted);
}

RenderingMutationResult RenderingService::upsertSegmentDefinition(SegmentDefinition segment) const
{
    if (!segmentDefinitionReferencesKnownOutputs(renderingManager_, segment) ||
        !segmentDefinitionFitsOutputBounds(renderingManager_, segment))
    {
        return mutationResult(RenderingMutationOutcome::InvalidRequest);
    }

    const bool existed = findSegmentDefinitionConfig(segment.key).has_value();
    if (!renderingManager_.addSegmentDefinition(std::move(segment)))
    {
        return mutationResult(RenderingMutationOutcome::Conflict);
    }

    return mutationResult(existed ? RenderingMutationOutcome::Updated : RenderingMutationOutcome::Created);
}

} // namespace lumalink::module::http