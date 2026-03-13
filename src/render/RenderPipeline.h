#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "kernel/EffectManager.h"
#include "kernel/PaletteManager.h"
#include "kernel/RenderingManager.h"
#include "render/ConfiguredRenderStateStore.h"
#include "render/OutputFactory.h"
#include "render/OutputRangeResolver.h"
#include "render/PaletteFactory.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderStateTypes.h"

namespace PicoLED
{

#ifndef PICOLED_RENDERING_BUSY_SKIP_BUDGET
#define PICOLED_RENDERING_BUSY_SKIP_BUDGET 3
#endif
static constexpr uint32_t RenderingBusySkipBudget = PICOLED_RENDERING_BUSY_SKIP_BUDGET;

struct RenderPipelineTelemetry
{
    uint32_t outputsTotal = 0;
    uint32_t outputsAddressableTotal = 0;
    uint32_t showCallsTotal = 0;
    uint32_t showSkippedBusyTotal = 0;
    uint32_t mappingMissTotal = 0;
    uint32_t busyWarningTotal = 0;
    uint32_t renderedFramesTotal = 0;
    uint32_t lastFrameStartedAtMs = 0;
    uint32_t nextFrameDueAtMs = 0;
    RenderStateChange lastAppliedChangeMask = RenderStateChange::None;
    RenderChangeClass lastAppliedChangeClass = RenderChangeClass::None;
};

class RenderPipeline
{
  public:
    RenderPipeline(RenderingManager& renderingManager, PaletteManager& paletteManager,
                   IRenderCommandQueue& renderCommandQueue, const EffectManager* effectManager = nullptr);

    [[nodiscard]] bool loop(uint32_t nowMs);
    [[nodiscard]] RenderPipelineTelemetry telemetry() const;
    [[nodiscard]] const AppliedRenderStateSnapshot& appliedState() const;

  private:
    friend struct RenderPipelineTestAccess;

    struct ResolvedEffectAssignment;

    [[nodiscard]] RenderStateChange determineAppliedChangeMask(const ConfiguredRenderSegmentState& configuredSegment,
                                                               const AppliedRenderSegmentState& appliedSegment) const;
    [[nodiscard]] ResolvedEffectAssignment
    resolveEffectAssignment(const ConfiguredRenderEffectAssignment& assignment) const;
    [[nodiscard]] RuntimePaletteHandle resolvePalette(const PaletteSourceConfig& paletteSource) const;
    [[nodiscard]] bool reconfigureFromOutputsConfig(const OutputsConfig& outputsConfig);
    [[nodiscard]] bool adoptOutputsBuildResult(OutputBuildResult buildResult);
    void rebuildResolver();
    void refreshRuntimeTotals();
    void applyEffectAssignment(AppliedRenderSegmentState& renderer,
                               const ConfiguredRenderEffectAssignment& configuredAssignment, bool resetRuntimeState);
    void refreshPalette(AppliedRenderSegmentState& renderer);
    void applyEffectParameters(AppliedRenderSegmentState& renderer,
                               std::span<const RenderEffectParameterDto> effectParameters);
    void updateAppliedConfigSummary(AppliedRenderSegmentState& renderer,
                                    const ConfiguredRenderSegmentState& configuredSegment) const;
    [[nodiscard]] bool reconcileConfiguredState(const ConfiguredRenderStateSnapshot& configuredSnapshot);
    [[nodiscard]] bool addOrUpdateOutput(const AddOutputRenderCommand& command);
    [[nodiscard]] bool deleteOutput(const DeleteOutputRenderCommand& command);
    [[nodiscard]] bool addOrUpdateSegment(const AddSegmentRenderCommand& command);
    [[nodiscard]] bool deleteSegment(const DeleteSegmentRenderCommand& command);
    [[nodiscard]] bool setSegmentRenderMode(const SetSegmentRenderModeRenderCommand& command);
    [[nodiscard]] bool setSegmentPalette(const SetSegmentPaletteRenderCommand& command);
    [[nodiscard]] bool setSegmentEffect(const SetSegmentEffectRenderCommand& command);
    [[nodiscard]] bool setSegmentEffectParameters(const SetSegmentEffectParametersRenderCommand& command);
    [[nodiscard]] bool setSegmentDisplay(const SetSegmentDisplayRenderCommand& command);
    [[nodiscard]] bool drainCommandQueue();
    [[nodiscard]] bool applyCommand(const RenderCommand& command);
    [[nodiscard]] std::optional<PixelView> pixelsForSegment(std::string_view key);
    [[nodiscard]] const OutputBuildResult& outputs() const;
    [[nodiscard]] bool segmentDefinitionReferencesKnownOutputs(const SegmentDefinitionConfig& segmentDefinition) const;
    void removeSegmentsMappedToOutput(std::string_view outputKey);
    static void clearPixels(PixelView& pixels);
    static void copyDisplayBufferToPixels(std::span<const Color> colors, PixelView& pixels);
    bool showOutputs();
    void scheduleNextFrame(AppliedRenderSegmentState& renderer, uint32_t nowMs, uint32_t nextFrameDueInMs);
    [[nodiscard]] bool renderDueFrame(uint32_t nowMs);

    RenderingManager& renderingManager_;
    PaletteManager& paletteManager_;
    IRenderCommandQueue& renderCommandQueue_;
    const EffectManager* effectManager_ = nullptr;
    OutputsConfig outputsConfig_{};
    SegmentConfig segmentConfig_{};
    ConfiguredRenderStateStore configuredState_{};
    OutputBuildResult buildResult_{};
    std::unique_ptr<OutputRangeResolver> resolver_{};
    std::vector<uint32_t> consecutiveBusySkips_{};
    uint32_t outputGeneration_ = 0;
    uint32_t mappingGeneration_ = 0;
    AppliedRenderStateSnapshot appliedState_{};
    RenderPipelineTelemetry telemetry_{};
    bool initialized_ = false;
    bool pendingOutputShow_ = false;
};

} // namespace PicoLED