#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "render/BaseEffect.h"
#include "kernel/PaletteManager.h"
#include "output/OutputManager.h"

namespace PicoLED
{

struct RenderPipelineTelemetry
{
    uint32_t renderedFramesTotal = 0;
    uint32_t lastFrameStartedAtMs = 0;
    uint32_t nextFrameDueAtMs = 0;
    uint32_t renderAppliedStateVersion = 0;
};

class RenderPipeline
{
  public:
    RenderPipeline(OutputManager& outputManager, PaletteManager& paletteManager);

    bool begin();
    [[nodiscard]] bool ready() const;
    bool registerSegment(std::string_view segmentKey, std::string_view paletteId, Render::BaseEffectPtr effect = {});
    bool unregisterSegment(std::string_view segmentKey);
    void clearSegments();
    bool setSegmentPalette(std::string_view segmentKey, std::string_view paletteId);
    bool setSegmentEffect(std::string_view segmentKey, Render::BaseEffectPtr effect);
    [[nodiscard]] std::size_t rendererCount() const;
    [[nodiscard]] bool loop(uint32_t nowMs);
    [[nodiscard]] RenderPipelineTelemetry telemetry() const;

  private:
    struct ManagedSegmentRenderer
    {
        std::string segmentKey{};
        std::string paletteId{};
        RuntimePaletteHandle palette{};
        Render::BaseEffectPtr effect{};
        uint64_t paletteVersion = 0;
        uint32_t renderedFrames = 0;
        uint32_t nextFrameDueAtMs = 0;
    };

    [[nodiscard]] ManagedSegmentRenderer* findRenderer(std::string_view segmentKey);
    [[nodiscard]] const ManagedSegmentRenderer* findRenderer(std::string_view segmentKey) const;
    void ensureEffect(ManagedSegmentRenderer& renderer);
    void refreshPalette(ManagedSegmentRenderer& renderer);
    [[nodiscard]] uint32_t rendererFrameIntervalMs(ManagedSegmentRenderer& renderer);
    void scheduleNextFrame(ManagedSegmentRenderer& renderer, uint32_t nowMs, uint32_t frameIntervalMs);
    [[nodiscard]] bool renderDueFrame(uint32_t nowMs);

    OutputManager& outputManager_;
    PaletteManager& paletteManager_;
    std::vector<ManagedSegmentRenderer> renderers_{};
    RenderPipelineTelemetry telemetry_{};
    bool initialized_ = false;
};

} // namespace PicoLED