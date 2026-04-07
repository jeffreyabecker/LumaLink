#include "modules/http/firmware/HttpRenderingServices.h"

#include "modules/http/firmware/HttpRenderingSerialization.h"
#include "render/OutputJson.h"

namespace lumalink
{

namespace
{

using namespace http_rendering_serialization;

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

[[nodiscard]] const OutputDefinition* findOutputDefinition(const RenderingManager& renderingManager,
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
    for (std::size_t index = 0; index < definition.runs.size(); ++index)
    {
        const SegmentRunConfig& run = definition.runs[index];
        if (hasOverlappingRun(std::span<const SegmentRunConfig>{definition.runs.data(), index}, run))
        {
            return false;
        }

        const OutputDefinition* output = findOutputDefinition(renderingManager, run.outputKey);
        if (output == nullptr)
        {
            return false;
        }

        const uint64_t physicalEnd = static_cast<uint64_t>(run.physicalStart) + run.physicalLength;
        if (physicalEnd > outputPhysicalLength(*output))
        {
            return false;
        }
    }

    return true;
}

[[nodiscard]] HttpRenderingMutationResult mutationResult(HttpRenderingMutationOutcome outcome, uint32_t stateVersion,
                                                         std::optional<uint32_t> previousStateVersion = std::nullopt)
{
    return HttpRenderingMutationResult{outcome, stateVersion, previousStateVersion};
}

} // namespace

HttpRenderingReadService::HttpRenderingReadService(const RenderingManager& renderingManager,
                                                   const OutputFactory& outputFactory)
    : renderingManager_(renderingManager), outputFactory_(outputFactory)
{
}

const OutputFactory& HttpRenderingReadService::outputFactory() const
{
    return outputFactory_;
}

HttpRenderingOutputsView HttpRenderingReadService::listOutputs() const
{
    return HttpRenderingOutputsView{renderingManager_.stateVersion(), renderingManager_.outputsConfig().outputs};
}

HttpRenderingLookupResult<OutputDefinition> HttpRenderingReadService::findOutput(std::string_view outputKey) const
{
    const OutputDefinition* output = http_rendering_serialization::findOutput(renderingManager_, outputKey);
    return HttpRenderingLookupResult<OutputDefinition>{output == nullptr ? HttpRenderingLookupOutcome::NotFound
                                                                         : HttpRenderingLookupOutcome::Ok,
                                                       renderingManager_.stateVersion(), output};
}

HttpRenderingLookupResult<SegmentDefinitionConfig>
HttpRenderingReadService::findSegmentDefinition(std::string_view segmentKey) const
{
    const SegmentDefinitionConfig* definition =
        http_rendering_serialization::findSegmentDefinition(renderingManager_, segmentKey);
    return HttpRenderingLookupResult<SegmentDefinitionConfig>{
        definition == nullptr ? HttpRenderingLookupOutcome::NotFound : HttpRenderingLookupOutcome::Ok,
        renderingManager_.stateVersion(), definition};
}

HttpRenderingSegmentDefinitionsView HttpRenderingReadService::listSegmentDefinitions() const
{
    return HttpRenderingSegmentDefinitionsView{renderingManager_.stateVersion(),
                                               renderingManager_.segmentConfig().segments};
}

HttpRenderingSegmentStatesView HttpRenderingReadService::listSegmentStates() const
{
    return HttpRenderingSegmentStatesView{effectiveStateVersion(renderingManager_),
                                          renderingManager_.effectiveSegments()};
}

HttpRenderingLookupResult<ConfiguredRenderSegmentState>
HttpRenderingReadService::findSegmentState(std::string_view segmentKey) const
{
    const ConfiguredRenderSegmentState* segment =
        http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey);
    return HttpRenderingLookupResult<ConfiguredRenderSegmentState>{
        segment == nullptr ? HttpRenderingLookupOutcome::NotFound : HttpRenderingLookupOutcome::Ok,
        effectiveStateVersion(renderingManager_), segment};
}

HttpRenderingMutationService::HttpRenderingMutationService(RenderingManager& renderingManager)
    : renderingManager_(renderingManager)
{
}

HttpRenderingMutationResult HttpRenderingMutationService::deleteOutput(std::string_view outputKey) const
{
    if (http_rendering_serialization::findOutput(renderingManager_, outputKey) == nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, renderingManager_.stateVersion());
    }

    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    if (!renderingManager_.removeOutput(outputKey))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, renderingManager_.stateVersion(),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Deleted, renderingManager_.stateVersion(),
                          previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::upsertOutput(OutputDefinition output) const
{
    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    const std::string outputKeyValue(outputKey(output));
    const bool existed = http_rendering_serialization::findOutput(renderingManager_, outputKeyValue) != nullptr;
    if (!renderingManager_.addOutput(std::move(output)))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, renderingManager_.stateVersion(),
                              previousStateVersion);
    }

    return mutationResult(existed ? HttpRenderingMutationOutcome::Updated : HttpRenderingMutationOutcome::Created,
                          renderingManager_.stateVersion(), previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::deleteSegmentDefinition(std::string_view segmentKey) const
{
    if (http_rendering_serialization::findSegmentDefinition(renderingManager_, segmentKey) == nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, renderingManager_.stateVersion());
    }

    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    if (!renderingManager_.removeSegmentDefinition(segmentKey))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, renderingManager_.stateVersion(),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Deleted, renderingManager_.stateVersion(),
                          previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::upsertSegmentDefinition(SegmentDefinitionConfig segment) const
{
    if (segment.key.empty() || segment.title.empty() ||
        !segmentDefinitionReferencesKnownOutputs(renderingManager_, segment) ||
        !segmentDefinitionFitsOutputBounds(renderingManager_, segment))
    {
        return mutationResult(HttpRenderingMutationOutcome::InvalidRequest, renderingManager_.stateVersion());
    }

    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    const bool existed = http_rendering_serialization::findSegmentDefinition(renderingManager_, segment.key) != nullptr;
    if (!renderingManager_.addSegmentDefinition(std::move(segment)))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, renderingManager_.stateVersion(),
                              previousStateVersion);
    }

    return mutationResult(existed ? HttpRenderingMutationOutcome::Updated : HttpRenderingMutationOutcome::Created,
                          renderingManager_.stateVersion(), previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::upsertSegmentState(std::string_view segmentKey) const
{
    if (!http_rendering_serialization::isSegmentKeyAllowed(renderingManager_, segmentKey))
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey) != nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    ConfiguredRenderSegmentState segment;
    segment.segmentKey = std::string(segmentKey);
    const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
    if (!renderingManager_.stageSegment(std::move(segment)))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Created, effectiveStateVersion(renderingManager_),
                          previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::deleteSegmentState(std::string_view segmentKey) const
{
    if (!http_rendering_serialization::isSegmentKeyAllowed(renderingManager_, segmentKey))
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey) == nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
    if (!renderingManager_.stageRemoveSegment(segmentKey))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Deleted, effectiveStateVersion(renderingManager_),
                          previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::updateSegmentRenderMode(std::string_view segmentKey,
                                                                                  SegmentRenderMode renderMode) const
{
    const ConfiguredRenderSegmentState* current =
        http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey);
    if (current == nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (current->renderMode == renderMode)
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
    if (!renderingManager_.stageSegmentRenderMode(segmentKey, renderMode))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Updated, effectiveStateVersion(renderingManager_),
                          previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::updateSegmentEnabled(std::string_view segmentKey,
                                                                               bool enabled) const
{
    if (!http_rendering_serialization::isSegmentKeyAllowed(renderingManager_, segmentKey))
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    const ConfiguredRenderSegmentState* current =
        http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey);
    if (current == nullptr)
    {
        if (!enabled)
        {
            return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
        }

        ConfiguredRenderSegmentState segment;
        segment.segmentKey = std::string(segmentKey);

        const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
        if (!renderingManager_.stageSegment(std::move(segment)))
        {
            return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                                  previousStateVersion);
        }

        return mutationResult(HttpRenderingMutationOutcome::Created, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    if (current->enabled == enabled)
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
    if (!renderingManager_.stageSegmentEnabled(segmentKey, enabled))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Updated, effectiveStateVersion(renderingManager_),
                          previousStateVersion);
}

HttpRenderingMutationResult
HttpRenderingMutationService::updateSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                                   std::vector<RenderPaletteParameterDto> paletteParameters) const
{
    const ConfiguredRenderSegmentState* current =
        http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey);
    if (current == nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (current->paletteSource == paletteSource && current->paletteParameters == paletteParameters)
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
    if (!renderingManager_.stageSegmentPalette(segmentKey, std::move(paletteSource), paletteParameters))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Updated, effectiveStateVersion(renderingManager_),
                          previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::updateSegmentDisplay(std::string_view segmentKey,
                                                                               std::vector<lw::Color> colors) const
{
    if (http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey) == nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (!renderingManager_.setSegmentDisplay(segmentKey, std::move(colors)))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_));
    }

    return mutationResult(HttpRenderingMutationOutcome::Updated, effectiveStateVersion(renderingManager_));
}

HttpRenderingMutationResult
HttpRenderingMutationService::replaceSegmentEffectStages(std::string_view segmentKey,
                                                         std::vector<ConfiguredRenderEffectStage> effectStages) const
{
    const ConfiguredRenderSegmentState* current =
        http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey);
    if (current == nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (current->effectStages == effectStages)
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
    if (!renderingManager_.stageSegmentEffectStages(segmentKey, effectStages))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Updated, effectiveStateVersion(renderingManager_),
                          previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::deleteSegmentEffectStage(std::string_view segmentKey,
                                                                                   uint32_t stageIndex) const
{
    const ConfiguredRenderSegmentState* current =
        http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey);
    if (current == nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (stageIndex >= current->effectStages.size())
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
    if (!renderingManager_.stageRemoveSegmentEffectStage(segmentKey, stageIndex))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Deleted, effectiveStateVersion(renderingManager_),
                          previousStateVersion);
}

HttpRenderingMutationResult
HttpRenderingMutationService::updateSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex,
                                                       ConfiguredRenderEffectStage effectStage) const
{
    const ConfiguredRenderSegmentState* current =
        http_rendering_serialization::findEffectiveSegment(renderingManager_, segmentKey);
    if (current == nullptr)
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (stageIndex < current->effectStages.size() && current->effectStages[stageIndex] == effectStage)
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
    if (!renderingManager_.stageSegmentEffectStage(segmentKey, stageIndex, std::move(effectStage)))
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Updated, effectiveStateVersion(renderingManager_),
                          previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::applyDraft() const
{
    if (!renderingManager_.hasStagedSegments())
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    if (!renderingManager_.applyStagedSegments())
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, renderingManager_.stateVersion(),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Applied, renderingManager_.stateVersion(),
                          previousStateVersion);
}

HttpRenderingMutationResult HttpRenderingMutationService::discardDraft() const
{
    if (!renderingManager_.hasStagedSegments())
    {
        return mutationResult(HttpRenderingMutationOutcome::NoChange, effectiveStateVersion(renderingManager_));
    }

    const uint32_t previousStateVersion = renderingManager_.stagedStateVersion();
    if (!renderingManager_.discardStagedSegments())
    {
        return mutationResult(HttpRenderingMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(HttpRenderingMutationOutcome::Discarded, effectiveStateVersion(renderingManager_),
                          previousStateVersion);
}

} // namespace lumalink