#include "render/RenderCommand.h"

#include <functional>
#include <span>
#include <string>
#include <vector>

#include "modules/effects_core/firmware/EffectsCoreModule.h"
#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool AddSegmentRenderCommand::applyTo(RenderPipelineState& state, RenderPipelineDependencies& dependencies) const
{
    const ConfiguredRenderSegmentState& configured = configuredSegment;
    if (configured.segmentKey.empty())
    {
        return false;
    }

    RenderSegmentState runtimeSegment;
    runtimeSegment.segmentKey = configured.segmentKey;
    runtimeSegment.enabled = configured.enabled;
    runtimeSegment.renderMode = configured.renderMode;
    runtimeSegment.palette = render::commands::resolvePalette(dependencies, configured.paletteSource);
    render::commands::applyPaletteParameters(dependencies, runtimeSegment.palette.get(), configured.paletteParameters);

    runtimeSegment.effectStages.clear();
    runtimeSegment.effectStages.reserve(configured.effectStages.size());
    if (configured.effectStages.empty())
    {
        runtimeSegment.effectStages.push_back(render::commands::makeEffectStageRuntime(
            dependencies,
            makeConfiguredRenderEffectStage(std::string(EffectsCoreModule::DefaultEffectId))));
        dependencies.logger.trace("Segment {} had no configured stages; inserted default stage", configured.segmentKey);
    }
    else
    {
        for (const ConfiguredRenderEffectStage& stage : configured.effectStages)
        {
            runtimeSegment.effectStages.push_back(render::commands::makeEffectStageRuntime(dependencies, stage));
        }
    }

    dependencies.logger.trace(
        "Upserting runtime segment {}: enabled={} mode={} paletteSource={} paletteParams={} stages={}",
        configured.segmentKey, configured.enabled,
        std::string(render::commands::renderModeName(configured.renderMode)),
        configured.paletteSource, configured.paletteParameters.size(), configured.effectStages.size());

    std::vector<std::string_view> outputKeys;
    std::vector<lw::PixelView<lw::Color>> slices;

    if (segmentDefinition.has_value() && !segmentDefinition->runs.empty())
    {
        outputKeys.reserve(segmentDefinition->runs.size());
        slices.reserve(segmentDefinition->runs.size());

        for (std::size_t index = 0; index < segmentDefinition->runs.size(); ++index)
        {
            const SegmentRunConfig& run = segmentDefinition->runs[index];
            if (run.outputKey.empty() || run.physicalLength == 0 ||
                render::commands::hasOverlappingRunWithinSegment(
                    std::span<const SegmentRunConfig>{segmentDefinition->runs.data(), index}, run))
            {
                dependencies.logger.trace(
                    "Segment {} run[{}] invalid: outputKey='{}' length={} overlapping={}",
                    configured.segmentKey, index, run.outputKey, run.physicalLength,
                    render::commands::hasOverlappingRunWithinSegment(
                        std::span<const SegmentRunConfig>{segmentDefinition->runs.data(), index}, run));
                dependencies.logger.warn("Failed to resolve pixels for segment: {}", configured.segmentKey);
                return false;
            }

            auto outputIterator = state.outputs_.find(run.outputKey);
            if (outputIterator == state.outputs_.end() || outputIterator->second.bus == nullptr)
            {
                dependencies.logger.trace("Segment {} run[{}] could not bind output '{}'",
                                          configured.segmentKey, index, run.outputKey);
                dependencies.logger.warn("Failed to resolve pixels for segment: {}", configured.segmentKey);
                return false;
            }

            lw::PixelView<lw::Color>& pixels = outputIterator->second.bus->pixels();
            const uint64_t physicalEnd = static_cast<uint64_t>(run.physicalStart) + run.physicalLength;
            if (physicalEnd > pixels.size())
            {
                dependencies.logger.trace(
                    "Segment {} run[{}] out of range: start={} length={} outputPixels={}",
                    configured.segmentKey, index, run.physicalStart, run.physicalLength, pixels.size());
                dependencies.logger.warn("Failed to resolve pixels for segment: {}", configured.segmentKey);
                return false;
            }

            outputKeys.push_back(outputIterator->first);
            slices.push_back(pixels.slice(run.physicalStart, run.physicalStart + run.physicalLength));
        }
    }
    else
    {
        auto outputIterator = state.outputs_.find(configured.segmentKey);
        if (outputIterator == state.outputs_.end() || outputIterator->second.bus == nullptr)
        {
            dependencies.logger.trace("Segment {} could not bind implicit output with same key", configured.segmentKey);
            dependencies.logger.warn("Failed to resolve pixels for segment: {}", configured.segmentKey);
            return false;
        }

        outputKeys.push_back(outputIterator->first);
        slices.push_back(outputIterator->second.bus->pixels());
    }

    runtimeSegment.outputKeys = std::move(outputKeys);
    if (slices.empty())
    {
        runtimeSegment.pixels = lw::PixelView<lw::Color>{};
        dependencies.logger.trace("Segment {} resolved zero slices", configured.segmentKey);
        dependencies.logger.warn("Failed to resolve pixels for segment: {}", configured.segmentKey);
        return false;
    }

    if (slices.size() == 1U)
    {
        runtimeSegment.pixels = slices.front();
        dependencies.logger.trace("Segment {} bound single pixel slice with {} pixels",
                                  configured.segmentKey, runtimeSegment.pixels.size());
    }
    else
    {
        std::vector<std::reference_wrapper<lw::PixelView<lw::Color>>> sliceReferences;
        sliceReferences.reserve(slices.size());
        for (lw::PixelView<lw::Color>& slice : slices)
        {
            sliceReferences.emplace_back(slice);
        }

        runtimeSegment.pixels = lw::PixelView<lw::Color>::concatenate(
            std::span<const std::reference_wrapper<lw::PixelView<lw::Color>>>{
                sliceReferences.data(), sliceReferences.size()});
        dependencies.logger.trace("Segment {} concatenated {} slices into {} pixels",
                                  configured.segmentKey, slices.size(), runtimeSegment.pixels.size());
    }

    render::commands::resetSegmentRuntime(runtimeSegment);
    const bool wasExisting = state.runtimeSegments_.count(configured.segmentKey) > 0;
    state.runtimeSegments_[runtimeSegment.segmentKey] = std::move(runtimeSegment);

    dependencies.logger.info("{} runtime segment: {} (definition={})",
                             wasExisting ? "Updated" : "Added",
                             configured.segmentKey,
                             segmentDefinition.has_value() ? segmentDefinition->key : "none");

    return true;
}

} // namespace lumalink
