#pragma once

#include <cstdint>

#include "kernel/PaletteManager.h"
#include "output/OutputManager.h"
#include "render/RenderState.h"

namespace PicoLED
{

struct RenderPipelineTelemetry
{
    uint32_t renderedFramesTotal = 0;
    uint32_t lastFrameStartedAtMs = 0;
    uint32_t nextFrameDueAtMs = 0;
    uint32_t renderAppliedStateVersion = 0;
    RenderStateChange lastAppliedChangeMask = RenderStateChange::None;
    RenderChangeClass lastAppliedChangeClass = RenderChangeClass::None;
};

class RenderPipeline
{
  public:
    RenderPipeline(OutputManager& outputManager, PaletteManager& paletteManager,
                   const IConfiguredRenderStateSource& configuredStateSource,
                   const IRenderEffectResolver* effectResolver = nullptr);

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] std::size_t rendererCount() const;
    [[nodiscard]] bool loop(uint32_t nowMs);
    [[nodiscard]] RenderPipelineTelemetry telemetry() const;
    [[nodiscard]] const AppliedRenderStateSnapshot& appliedState() const;

  private:
    [[nodiscard]] RenderStateChange determineAppliedChangeMask(const ConfiguredRenderSegmentState& configuredSegment,
                                                               const AppliedRenderSegmentState& appliedSegment) const;
    [[nodiscard]] Render::BaseEffectPtr createEffect(std::string_view effectId) const;
    void ensureEffect(AppliedRenderSegmentState& renderer, std::string_view effectId);
    void refreshPalette(AppliedRenderSegmentState& renderer);
    void applyEffectParameters(AppliedRenderSegmentState& renderer);
    void populateConfiguredFields(AppliedRenderSegmentState& renderer,
                                  const ConfiguredRenderSegmentState& configuredSegment) const;
    [[nodiscard]] bool reconcileConfiguredState();
    void scheduleNextFrame(AppliedRenderSegmentState& renderer, uint32_t nowMs, uint32_t nextFrameDueInMs);
    [[nodiscard]] bool renderDueFrame(uint32_t nowMs);

    OutputManager& outputManager_;
    PaletteManager& paletteManager_;
    const IConfiguredRenderStateSource& configuredStateSource_;
    const IRenderEffectResolver* effectResolver_ = nullptr;
    AppliedRenderStateSnapshot appliedState_{};
    RenderPipelineTelemetry telemetry_{};
    bool initialized_ = false;
};

} // namespace PicoLED