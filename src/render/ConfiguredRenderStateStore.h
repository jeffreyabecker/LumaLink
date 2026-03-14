#pragma once

#include <algorithm>
#include <string_view>
#include <utility>
#include <vector>

#include "render/RenderStateDiff.h"

namespace PicoLED
{

class ConfiguredRenderStateStore
{
  public:
    [[nodiscard]] ConfiguredRenderStateSnapshot snapshot() const { return snapshot_; }

    [[nodiscard]] bool upsertSegment(ConfiguredRenderSegmentState segment)
    {
        if (segment.segmentKey.empty())
        {
            return false;
        }

        ConfiguredRenderSegmentState* existing = findSegmentMutable(segment.segmentKey);
        if (existing == nullptr)
        {
            snapshot_.segments.push_back(std::move(segment));
            commitMutation(RenderStateChange::SegmentAdded);
            return true;
        }

        const RenderStateChange changeMask = determineConfiguredSegmentChange(*existing, segment);
        if (changeMask == RenderStateChange::None)
        {
            return false;
        }

        existing->renderMode = segment.renderMode;
        existing->paletteSource = std::move(segment.paletteSource);
        existing->effectAssignment = std::move(segment.effectAssignment);
        existing->overlayAssignment = std::move(segment.overlayAssignment);
        commitMutation(changeMask);
        return true;
    }

    [[nodiscard]] bool removeSegment(std::string_view segmentKey)
    {
        const auto iterator = std::find_if(snapshot_.segments.begin(), snapshot_.segments.end(),
                                           [segmentKey](const ConfiguredRenderSegmentState& segment)
                                           { return segment.segmentKey == segmentKey; });

        if (iterator == snapshot_.segments.end())
        {
            return false;
        }

        snapshot_.segments.erase(iterator);
        commitMutation(RenderStateChange::SegmentRemoved);
        return true;
    }

    [[nodiscard]] bool clear()
    {
        if (snapshot_.segments.empty())
        {
            return false;
        }

        snapshot_.segments.clear();
        commitMutation(RenderStateChange::SegmentRemoved);
        return true;
    }

    [[nodiscard]] bool setSegmentRenderMode(std::string_view segmentKey, const SegmentRenderMode renderMode)
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.renderMode = renderMode;
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentPalette(std::string_view segmentKey, PaletteSourceConfig paletteSource)
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.paletteSource = std::move(paletteSource);
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentEffect(std::string_view segmentKey, std::string effectId,
                                        std::vector<RenderEffectParameterDto> effectParameters = {})
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.effectAssignment.requestedEffectId = std::move(effectId);
        updated.effectAssignment.parameterValues = std::move(effectParameters);
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentEffectId(std::string_view segmentKey, std::string effectId)
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.effectAssignment.requestedEffectId = std::move(effectId);
        updated.effectAssignment.parameterValues.clear();
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentEffectParameters(std::string_view segmentKey,
                                                  std::vector<RenderEffectParameterDto> effectParameters)
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.effectAssignment.parameterValues = std::move(effectParameters);
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentOverlay(std::string_view segmentKey, std::string effectId,
                                         std::vector<RenderEffectParameterDto> effectParameters = {})
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.overlayAssignment.requestedEffectId = std::move(effectId);
        updated.overlayAssignment.parameterValues = std::move(effectParameters);
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentOverlayParameters(std::string_view segmentKey,
                                                   std::vector<RenderEffectParameterDto> effectParameters)
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.overlayAssignment.parameterValues = std::move(effectParameters);
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setTopologyGenerations(const uint32_t outputGeneration, const uint32_t mappingGeneration)
    {
        RenderStateChange changeMask = RenderStateChange::None;

        if (snapshot_.outputGeneration != outputGeneration)
        {
            snapshot_.outputGeneration = outputGeneration;
            changeMask |= RenderStateChange::OutputTopology;
        }

        if (snapshot_.mappingGeneration != mappingGeneration)
        {
            snapshot_.mappingGeneration = mappingGeneration;
            changeMask |= RenderStateChange::SegmentTopology;
        }

        if (changeMask == RenderStateChange::None)
        {
            return false;
        }

        commitMutation(changeMask);
        return true;
    }

  private:
    [[nodiscard]] ConfiguredRenderSegmentState* findSegmentMutable(std::string_view segmentKey)
    {
        const auto iterator = std::find_if(snapshot_.segments.begin(), snapshot_.segments.end(),
                                           [segmentKey](const ConfiguredRenderSegmentState& segment)
                                           { return segment.segmentKey == segmentKey; });

        if (iterator == snapshot_.segments.end())
        {
            return nullptr;
        }

        return &(*iterator);
    }

    void commitMutation(const RenderStateChange changeMask)
    {
        snapshot_.stateVersion += 1U;
        snapshot_.lastCommittedChangeMask = changeMask;
        snapshot_.lastCommittedChangeClass = classifyRenderStateChange(changeMask);
    }

    ConfiguredRenderStateSnapshot snapshot_{};
};

} // namespace PicoLED