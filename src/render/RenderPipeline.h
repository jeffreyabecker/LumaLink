#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "config/RenderingConfigs.h"
#include "core/IPixelBus.h"
#include "kernel/IFindEffectRegistrations.h"
#include "kernel/ICreatePalettes.h"
#include "observability/Logger.h"
#include "render/RenderCommandQueueDrainer.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderFrameRenderer.h"
#include "render/RenderSegmentState.h"
#include "render/RenderStateTypes.h"

namespace lumalink
{

class ICreateOutputBusses;

class RenderPipeline
{
  public:
    using PostRenderCallback = std::function<void(const RenderPipeline&)>;

    RenderPipeline(IRenderCommandQueue& renderCommandQueue, ICreateOutputBusses& outputFactory,
                   const IFindEffectRegistrations* effectManager = nullptr,
                   const ICreatePalettes* paletteCatalogStore = nullptr,
                   Logger* logger = nullptr);

    [[nodiscard]] bool loop();
    [[nodiscard]] bool registerPostRenderCallback(std::string ownerKey, PostRenderCallback callback);

    [[nodiscard]] const std::map<std::string, RenderSegmentState>& runtimeSegments() const;

  private:
    friend struct RenderPipelineTestAccess;

    struct OutputRuntimeState
    {
        std::unique_ptr<lw::IPixelBus<lw::Color>> bus{};
        uint32_t busySkipCount = 0;
    };

    struct PostRenderCallbackRegistration
    {
        std::string ownerKey{};
        PostRenderCallback callback{};
    };

    IRenderCommandQueue& renderCommandQueue_;
    ICreateOutputBusses& outputFactory_;
    const IFindEffectRegistrations* effectManager_ = nullptr;
    const ICreatePalettes* paletteCatalogStore_ = nullptr;
    Logger* logger_ = nullptr;
    std::map<std::string, OutputRuntimeState> outputs_{};
    std::map<std::string, RenderSegmentState> runtimeSegments_{};
    std::vector<PostRenderCallbackRegistration> postRenderCallbacks_{};

    bool pendingOutputShow_ = false;
    bool idleStatePublished_ = false;
    uint32_t pipelineTickIndex_ = 0;
    RenderCommandQueueDrainer commandQueueDrainer_;
    RenderFrameRenderer frameRenderer_;

    [[nodiscard]] bool adoptOutputBus(std::string key, std::unique_ptr<lw::IPixelBus<lw::Color>> bus);
    [[nodiscard]] const lw::IPixelBus<lw::Color>* findOutputBus(std::string_view key) const;
    [[nodiscard]] RenderSegmentState* findRuntimeSegment(std::string_view key);
    [[nodiscard]] bool applyCommand(const RenderCommand& command);
    [[nodiscard]] bool addOrUpdateOutput(const AddOutputRenderCommand& command);
    [[nodiscard]] bool deleteOutput(const DeleteOutputRenderCommand& command);
    [[nodiscard]] bool addOrUpdateSegment(const AddSegmentRenderCommand& command);
    [[nodiscard]] bool deleteSegment(const DeleteSegmentRenderCommand& command);
    [[nodiscard]] bool setGlobalLightState(const SetGlobalLightStateRenderCommand& command);
    [[nodiscard]] bool setGlobalBrightness(const SetGlobalBrightnessRenderCommand& command);
    [[nodiscard]] bool setSegmentEnabled(const SetSegmentEnabledRenderCommand& command);
    [[nodiscard]] bool setSegmentRenderMode(const SetSegmentRenderModeRenderCommand& command);
    [[nodiscard]] bool setSegmentPalette(const SetSegmentPaletteRenderCommand& command);
    [[nodiscard]] bool setSegmentEffectStage(const SetSegmentEffectStageRenderCommand& command);
    [[nodiscard]] bool deleteSegmentEffectStage(const DeleteSegmentEffectStageRenderCommand& command);
    [[nodiscard]] bool setSegmentDisplay(const SetSegmentDisplayRenderCommand& command);
    [[nodiscard]] bool upsertRuntimeSegment(const ConfiguredRenderSegmentState& configuredSegment,
                                            const std::optional<SegmentDefinitionConfig>& segmentDefinition);
    [[nodiscard]] bool resolveSegmentPixels(RenderSegmentState& runtimeSegment,
                                            const std::optional<SegmentDefinitionConfig>& segmentDefinition);
    [[nodiscard]] RuntimePaletteHandle resolvePalette(std::string_view paletteSource) const;
    void applyPaletteParameters(RuntimePaletteInterface* palette,
                                std::span<const RenderPaletteParameterDto> paletteParameters) const;
    [[nodiscard]] render::BaseEffectPtr resolveEffect(std::string_view effectId) const;
    [[nodiscard]] render::BaseEffectPtr
    makeEffectStageRuntime(const ConfiguredRenderEffectStage& configuredStage) const;
    void buildEffectStages(RenderSegmentState& runtimeSegment,
                           std::span<const ConfiguredRenderEffectStage> configuredStages) const;
    void applyEffectParameters(render::BaseEffect* effect,
                               std::span<const RenderEffectParameterDto> effectParameters) const;
    void resetSegmentRuntime(RenderSegmentState& runtimeSegment) const;
    [[nodiscard]] bool showOutputs();
    void clearOutputPixels(lw::PixelView<lw::Color>& pixels) const;
    void notifyPostRenderCallbacks() const;
    void copyDisplayBufferToPixels(std::span<const lw::Color> colors, lw::PixelView<lw::Color>& pixels) const;

    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
};

} // namespace lumalink