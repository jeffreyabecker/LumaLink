#pragma once

#include <algorithm>
#include <string_view>
#include <utility>
#include <vector>

#include "render/RenderStateTypes.h"

namespace PicoLED
{

[[nodiscard]] inline RenderStateChange determineConfiguredSegmentChange(const ConfiguredRenderSegmentState& current,
                                                                        const ConfiguredRenderSegmentState& updated)
{
    RenderStateChange changeMask = RenderStateChange::None;

    if (current.enabled != updated.enabled)
    {
        changeMask |= RenderStateChange::SegmentEnabled;
    }

    if (current.renderMode != updated.renderMode)
    {
        changeMask |= RenderStateChange::RenderMode;
    }

    if (current.paletteSource != updated.paletteSource)
    {
        changeMask |= RenderStateChange::PaletteSelection;
    }

    if (current.paletteParameters != updated.paletteParameters)
    {
        changeMask |= RenderStateChange::PaletteParameters;
    }

    if (current.effectStages != updated.effectStages)
    {
        changeMask |= RenderStateChange::EffectSelection;
        changeMask |= RenderStateChange::EffectParameters;
        changeMask |= RenderStateChange::OverlaySelection;
        changeMask |= RenderStateChange::OverlayParameters;
    }

    return changeMask;
}

class ConfiguredRenderStateStore
{
  public:
    [[nodiscard]] uint32_t stateVersion() const { return stateVersion_; }
    [[nodiscard]] uint32_t outputGeneration() const { return outputGeneration_; }
    [[nodiscard]] uint32_t mappingGeneration() const { return mappingGeneration_; }
    [[nodiscard]] const std::vector<ConfiguredRenderSegmentState>& segments() const { return segments_; }

    [[nodiscard]] bool upsertSegment(ConfiguredRenderSegmentState segment)
    {
        if (segment.segmentKey.empty())
        {
            return false;
        }

        ConfiguredRenderSegmentState* existing = findSegmentMutable(segment.segmentKey);
        if (existing == nullptr)
        {
            segments_.push_back(std::move(segment));
            commitMutation(RenderStateChange::SegmentAdded);
            return true;
        }

        const RenderStateChange changeMask = determineConfiguredSegmentChange(*existing, segment);
        if (changeMask == RenderStateChange::None)
        {
            return false;
        }

        existing->renderMode = segment.renderMode;
        existing->enabled = segment.enabled;
        existing->paletteSource = std::move(segment.paletteSource);
        existing->paletteParameters = std::move(segment.paletteParameters);
        existing->effectStages = std::move(segment.effectStages);
        commitMutation(changeMask);
        return true;
    }

    [[nodiscard]] bool removeSegment(std::string_view segmentKey)
    {
        const auto iterator =
            std::find_if(segments_.begin(), segments_.end(), [segmentKey](const ConfiguredRenderSegmentState& segment)
                         { return segment.segmentKey == segmentKey; });

        if (iterator == segments_.end())
        {
            return false;
        }

        segments_.erase(iterator);
        commitMutation(RenderStateChange::SegmentRemoved);
        return true;
    }

    [[nodiscard]] bool clear()
    {
        if (segments_.empty())
        {
            return false;
        }

        segments_.clear();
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

    [[nodiscard]] bool setSegmentEnabled(std::string_view segmentKey, const bool enabled)
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.enabled = enabled;
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                         std::vector<RenderPaletteParameterDto> paletteParameters = {})
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.paletteSource = std::move(paletteSource);
        updated.paletteParameters = std::move(paletteParameters);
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
        if (updated.effectStages.empty())
        {
            updated.effectStages.push_back(makeConfiguredRenderEffectStage());
        }

        updated.effectStages[0].requestedEffectId = std::move(effectId);
        updated.effectStages[0].parameterValues = std::move(effectParameters);
        updated.effectStages[0].enabled = true;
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
        if (updated.effectStages.empty())
        {
            updated.effectStages.push_back(makeConfiguredRenderEffectStage());
        }

        updated.effectStages[0].requestedEffectId = std::move(effectId);
        updated.effectStages[0].parameterValues.clear();
        updated.effectStages[0].enabled = true;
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
        if (updated.effectStages.empty())
        {
            updated.effectStages.push_back(makeConfiguredRenderEffectStage());
        }

        updated.effectStages[0].parameterValues = std::move(effectParameters);
        updated.effectStages[0].enabled = true;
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
        if (updated.effectStages.size() < 2U)
        {
            updated.effectStages.resize(2U);
        }

        updated.effectStages[1].requestedEffectId = std::move(effectId);
        updated.effectStages[1].parameterValues = std::move(effectParameters);
        updated.effectStages[1].enabled = true;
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
        if (updated.effectStages.size() < 2U)
        {
            updated.effectStages.resize(2U);
        }

        updated.effectStages[1].parameterValues = std::move(effectParameters);
        updated.effectStages[1].enabled = true;
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentEffectStages(std::string_view segmentKey,
                                              std::vector<ConfiguredRenderEffectStage> effectStages)
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.effectStages = std::move(effectStages);
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setTopologyGenerations(const uint32_t outputGeneration, const uint32_t mappingGeneration)
    {
        RenderStateChange changeMask = RenderStateChange::None;

        if (outputGeneration_ != outputGeneration)
        {
            outputGeneration_ = outputGeneration;
            changeMask |= RenderStateChange::OutputTopology;
        }

        if (mappingGeneration_ != mappingGeneration)
        {
            mappingGeneration_ = mappingGeneration;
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
        const auto iterator =
            std::find_if(segments_.begin(), segments_.end(), [segmentKey](const ConfiguredRenderSegmentState& segment)
                         { return segment.segmentKey == segmentKey; });

        if (iterator == segments_.end())
        {
            return nullptr;
        }

        return &(*iterator);
    }

    void commitMutation(const RenderStateChange changeMask)
    {
        stateVersion_ += 1U;
        (void)changeMask;
    }

    uint32_t stateVersion_ = 0;
    uint32_t outputGeneration_ = 0;
    uint32_t mappingGeneration_ = 0;
    std::vector<ConfiguredRenderSegmentState> segments_{};
};

} // namespace PicoLED