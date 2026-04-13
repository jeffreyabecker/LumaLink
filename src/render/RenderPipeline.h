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

#include "kernel/RenderingConfigs.h"
#include "core/IPixelBus.h"
#include "kernel/IFindEffectRegistrations.h"
#include "kernel/ICreatePalettes.h"
#include "kernel/Logger.h"
#include "render/RenderCommandQueueDrainer.h"
#include "kernel/ThreadSafeQueue.h"
#include "render/RenderCommand.h"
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

    RenderPipeline(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue, ICreateOutputBusses& outputFactory,
                   const IFindEffectRegistrations* effectManager = nullptr,
                   const ICreatePalettes* paletteCatalogStore = nullptr,
                   Logger* logger = nullptr);

    void bindEffectManager(const IFindEffectRegistrations* effectManager);
    void bindPaletteCatalog(const ICreatePalettes* paletteCatalogStore);

     bool loop();
     bool registerPostRenderCallback(std::string ownerKey, PostRenderCallback callback);

     const std::map<std::string, RenderSegmentState>& runtimeSegments() const;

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

    ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue_;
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

     bool adoptOutputBus(std::string key, std::unique_ptr<lw::IPixelBus<lw::Color>> bus);
     const lw::IPixelBus<lw::Color>* findOutputBus(std::string_view key) const;
     RenderSegmentState* findRuntimeSegment(std::string_view key);
     bool applyCommand(const RenderCommand& command);
     bool addOrUpdateOutput(const AddOutputRenderCommand& command);
     bool deleteOutput(const DeleteOutputRenderCommand& command);
     bool addOrUpdateSegment(const AddSegmentRenderCommand& command);
     bool deleteSegment(const DeleteSegmentRenderCommand& command);
     bool setGlobalLightState(const SetGlobalLightStateRenderCommand& command);
     bool setGlobalBrightness(const SetGlobalBrightnessRenderCommand& command);
     bool setSegmentEnabled(const SetSegmentEnabledRenderCommand& command);
     bool setSegmentRenderMode(const SetSegmentRenderModeRenderCommand& command);
     bool setSegmentPalette(const SetSegmentPaletteRenderCommand& command);
     bool setSegmentEffectStage(const SetSegmentEffectStageRenderCommand& command);
     bool deleteSegmentEffectStage(const DeleteSegmentEffectStageRenderCommand& command);
     bool setSegmentDisplay(const SetSegmentDisplayRenderCommand& command);
     bool upsertRuntimeSegment(const ConfiguredRenderSegmentState& configuredSegment,
                                            const std::optional<SegmentDefinitionConfig>& segmentDefinition);
     bool resolveSegmentPixels(RenderSegmentState& runtimeSegment,
                                            const std::optional<SegmentDefinitionConfig>& segmentDefinition);
     RuntimePaletteHandle resolvePalette(std::string_view paletteSource) const;
    void applyPaletteParameters(RuntimePaletteInterface* palette,
                                std::span<const RenderPaletteParameterDto> paletteParameters) const;
     render::BaseEffectPtr resolveEffect(std::string_view effectId) const;
     render::BaseEffectPtr
    makeEffectStageRuntime(const ConfiguredRenderEffectStage& configuredStage) const;
    void buildEffectStages(RenderSegmentState& runtimeSegment,
                           std::span<const ConfiguredRenderEffectStage> configuredStages) const;
    void applyEffectParameters(render::BaseEffect* effect,
                               std::span<const RenderEffectParameterDto> effectParameters) const;
    void resetSegmentRuntime(RenderSegmentState& runtimeSegment) const;
     bool showOutputs();
    void clearOutputPixels(lw::PixelView<lw::Color>& pixels) const;
    void notifyPostRenderCallbacks() const;
    void copyDisplayBufferToPixels(std::span<const lw::Color> colors, lw::PixelView<lw::Color>& pixels) const;

    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
};

} // namespace lumalink