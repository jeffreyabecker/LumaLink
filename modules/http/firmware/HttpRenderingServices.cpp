#include "modules/http/firmware/HttpRenderingServices.h"

#include "modules/http/firmware/HttpRenderingSerialization.h"
#include "render/OutputJson.h"

namespace PicoLED
{

namespace
{

using namespace HttpRenderingSerialization;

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
    const OutputDefinition* output = HttpRenderingSerialization::findOutput(renderingManager_, outputKey);
    return HttpRenderingLookupResult<OutputDefinition>{output == nullptr ? HttpRenderingLookupOutcome::NotFound
                                                                         : HttpRenderingLookupOutcome::Ok,
                                                       renderingManager_.stateVersion(), output};
}

HttpRenderingLookupResult<SegmentDefinitionConfig>
HttpRenderingReadService::findSegmentDefinition(std::string_view segmentKey) const
{
    const SegmentDefinitionConfig* definition =
        HttpRenderingSerialization::findSegmentDefinition(renderingManager_, segmentKey);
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
        HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey);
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
    if (HttpRenderingSerialization::findOutput(renderingManager_, outputKey) == nullptr)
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
    const bool existed = HttpRenderingSerialization::findOutput(renderingManager_, outputKeyValue) != nullptr;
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
    if (HttpRenderingSerialization::findSegmentDefinition(renderingManager_, segmentKey) == nullptr)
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
    const uint32_t previousStateVersion = renderingManager_.stateVersion();
    const bool existed = HttpRenderingSerialization::findSegmentDefinition(renderingManager_, segment.key) != nullptr;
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
    if (!HttpRenderingSerialization::isSegmentKeyAllowed(renderingManager_, segmentKey))
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey) != nullptr)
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
    if (!HttpRenderingSerialization::isSegmentKeyAllowed(renderingManager_, segmentKey))
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    if (HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey) == nullptr)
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
        HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey);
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
    if (!HttpRenderingSerialization::isSegmentKeyAllowed(renderingManager_, segmentKey))
    {
        return mutationResult(HttpRenderingMutationOutcome::NotFound, effectiveStateVersion(renderingManager_));
    }

    const ConfiguredRenderSegmentState* current =
        HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey);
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
        HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey);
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
                                                                               std::vector<Color> colors) const
{
    if (HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey) == nullptr)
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
        HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey);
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
        HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey);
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
        HttpRenderingSerialization::findEffectiveSegment(renderingManager_, segmentKey);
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

} // namespace PicoLED