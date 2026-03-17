#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "config/RenderingConfigs.h"
#include "core/IPixelBus.h"
#include "kernel/EffectManager.h"
#include "render/RuntimePaletteTypes.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderStateTypes.h"

namespace PicoLED
{

class PaletteCatalogStore;

#ifndef PICOLED_RENDERING_BUSY_SKIP_BUDGET
#define PICOLED_RENDERING_BUSY_SKIP_BUDGET 3
#endif
static constexpr uint32_t RenderingBusySkipBudget = PICOLED_RENDERING_BUSY_SKIP_BUDGET;

struct RenderSegmentState
{
    struct EffectStageRuntime
    {
        std::string requestedEffectId{};
        RenderEffectStageKind stageKind = RenderEffectStageKind::Source;
        Render::BaseEffectPtr instance{};
    };

    std::string segmentKey{};
    std::vector<std::string_view> outputKeys{};
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    RuntimePaletteHandle palette{};
    std::vector<ConfiguredRenderEffectStage> configuredEffectStages{};
    std::vector<EffectStageRuntime> effectStages{};
    PicoLED::PixelView pixels;
    uint32_t renderedFrames = 0;
    uint32_t nextFrameDueAtMs = 0;
    bool offPixelsCleared = false;

    uint32_t appliedStateVersion = 0;
};

class RenderPipeline
{
  public:
    RenderPipeline(IRenderCommandQueue& renderCommandQueue, const EffectManager* effectManager = nullptr,
                   const PaletteCatalogStore* paletteCatalogStore = nullptr);

    [[nodiscard]] bool loop(uint32_t nowMs);

    [[nodiscard]] const std::map<std::string, RenderSegmentState>& runtimeSegments() const;

  private:
    friend struct RenderPipelineTestAccess;

    struct OutputRuntimeState
    {
        std::string key{};
        std::unique_ptr<lw::IPixelBus<Color>> bus{};
        uint32_t busySkipCount = 0;
    };

    IRenderCommandQueue& renderCommandQueue_;
    const EffectManager* effectManager_ = nullptr;
    const PaletteCatalogStore* paletteCatalogStore_ = nullptr;
    std::map<std::string, OutputRuntimeState> outputs_{};
    std::map<std::string, RenderSegmentState> runtimeSegments_{};

    bool pendingOutputShow_ = false;

    [[nodiscard]] bool adoptOutputBus(std::string key, std::unique_ptr<lw::IPixelBus<Color>> bus);
    [[nodiscard]] lw::IPixelBus<Color>* findOutputBus(std::string_view key);
    [[nodiscard]] const lw::IPixelBus<Color>* findOutputBus(std::string_view key) const;
    [[nodiscard]] RenderSegmentState* findRuntimeSegment(std::string_view key);
    [[nodiscard]] const RenderSegmentState* findRuntimeSegment(std::string_view key) const;
    [[nodiscard]] bool drainCommandQueue();
    [[nodiscard]] bool applyCommand(const RenderCommand& command);
    [[nodiscard]] bool addOrUpdateOutput(const AddOutputRenderCommand& command);
    [[nodiscard]] bool deleteOutput(const DeleteOutputRenderCommand& command);
    [[nodiscard]] bool addOrUpdateSegment(const AddSegmentRenderCommand& command);
    [[nodiscard]] bool deleteSegment(const DeleteSegmentRenderCommand& command);
    [[nodiscard]] bool setSegmentRenderMode(const SetSegmentRenderModeRenderCommand& command);
    [[nodiscard]] bool setSegmentPalette(const SetSegmentPaletteRenderCommand& command);
    [[nodiscard]] bool setSegmentEffectStage(const SetSegmentEffectStageRenderCommand& command);
    [[nodiscard]] bool deleteSegmentEffectStage(const DeleteSegmentEffectStageRenderCommand& command);
    [[nodiscard]] bool setSegmentDisplay(const SetSegmentDisplayRenderCommand& command);
    [[nodiscard]] bool syncPaletteStates();
    [[nodiscard]] bool syncEffectStates();
    [[nodiscard]] bool upsertRuntimeSegment(const ConfiguredRenderSegmentState& configuredSegment,
                                            const std::optional<SegmentDefinitionConfig>& segmentDefinition);
    [[nodiscard]] bool resolveSegmentPixels(RenderSegmentState& runtimeSegment,
                                            const std::optional<SegmentDefinitionConfig>& segmentDefinition);
    [[nodiscard]] RuntimePaletteHandle resolvePalette(std::string_view paletteSource) const;
    void applyPaletteParameters(RuntimePaletteInterface* palette,
                                std::span<const RenderPaletteParameterDto> paletteParameters) const;
    [[nodiscard]] Render::BaseEffectPtr resolveEffect(std::string_view effectId) const;
    [[nodiscard]] Render::BaseEffectPtr resolveFilter(std::string_view effectId) const;
    void buildEffectStages(RenderSegmentState& runtimeSegment,
                           std::span<const ConfiguredRenderEffectStage> configuredStages) const;
    void applyEffectParameters(Render::BaseEffect* effect,
                               std::span<const RenderEffectParameterDto> effectParameters) const;
    void resetSegmentRuntime(RenderSegmentState& runtimeSegment) const;
    [[nodiscard]] bool renderDueFrame(uint32_t nowMs);
    [[nodiscard]] bool showOutputs();
    void clearPixels(PixelView& pixels) const;
    void copyDisplayBufferToPixels(std::span<const Color> colors, PixelView& pixels) const;
};

} // namespace PicoLED