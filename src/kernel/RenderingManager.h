#pragma once

#include <span>
#include <string_view>

#include "config/RenderingConfigs.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/ConfiguredRenderStateStore.h"
#include "kernel/EffectRegistration.h"
#include "render/RenderCommandQueue.h"

namespace PicoLED
{

class EffectManager;
class RenderingControlService;

class RenderingManager
{
  public:
    explicit RenderingManager(ConfigurationManager& configurationManager);

    void bindEffectManager(const EffectManager& effectManager);
    void bindRenderCommandQueue(IRenderCommandQueue& renderCommandQueue);
    bool begin();
    [[nodiscard]] bool ready() const;

    [[nodiscard]] bool addOutput(OutputConfig outputConfig);
    [[nodiscard]] bool removeOutput(std::string_view outputKey);
    [[nodiscard]] bool addSegmentDefinition(SegmentDefinitionConfig segmentDefinition);
    [[nodiscard]] bool removeSegmentDefinition(std::string_view segmentKey);
    [[nodiscard]] bool upsertSegmentState(const SegmentRenderStateConfig& segmentConfig);
    [[nodiscard]] bool removeSegmentState(std::string_view segmentKey);
    [[nodiscard]] bool upsertSegment(ConfiguredRenderSegmentState segment);
    [[nodiscard]] bool removeSegment(std::string_view segmentKey);
    [[nodiscard]] bool clear();
    [[nodiscard]] bool setSegmentRenderMode(std::string_view segmentKey, SegmentRenderMode renderMode);
    [[nodiscard]] bool setSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                         std::vector<RenderPaletteParameterDto> paletteParameters = {});
    [[nodiscard]] bool setSegmentEffect(std::string_view segmentKey, std::string effectId,
                                        std::vector<RenderEffectParameterDto> effectParameters = {});
    [[nodiscard]] bool setSegmentOverlay(std::string_view segmentKey, std::string overlayId,
                                         std::vector<RenderEffectParameterDto> overlayParameters = {});
    [[nodiscard]] bool setSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex,
                                             ConfiguredRenderEffectStage effectStage);
    [[nodiscard]] bool removeSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex);
    [[nodiscard]] bool setSegmentEffectStages(std::string_view segmentKey,
                                              std::vector<ConfiguredRenderEffectStage> effectStages);
    [[nodiscard]] bool setSegmentDisplay(std::string_view segmentKey, std::vector<Color> colors);
    [[nodiscard]] bool replaceRenderStateConfig(RenderStateConfig renderStateConfig);
    [[nodiscard]] bool replaceOutputsConfig(OutputsConfig outputsConfig);
    [[nodiscard]] bool replaceSegmentConfig(SegmentConfig segmentConfig);

  private:
    friend class RenderingControlService;

    [[nodiscard]] uint32_t stateVersion() const;
    [[nodiscard]] uint32_t outputGeneration() const;
    [[nodiscard]] uint32_t mappingGeneration() const;
    [[nodiscard]] RenderStateConfig configuredRenderState() const;
    [[nodiscard]] const OutputsConfig& configuredOutputs() const;
    [[nodiscard]] const SegmentConfig& configuredSegments() const;
    [[nodiscard]] bool hasOutputDefinition(std::string_view outputKey) const;
    [[nodiscard]] bool hasSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] bool segmentDefinitionReferencesKnownOutputs(const SegmentDefinitionConfig& definition) const;
    void removeSegmentsMappedToOutput(std::string_view outputKey, SegmentConfig& segmentConfig,
                                      ConfiguredRenderStateStore& configuredState) const;
    void publishFullState();
    void appendSegmentSnapshot(const ConfiguredRenderSegmentState& segment, RenderCommandBatch& commands) const;
    void publishConfiguredSegmentChanges(const std::vector<ConfiguredRenderSegmentState>& previousSegments,
                                         const std::vector<ConfiguredRenderSegmentState>& currentSegments);
    [[nodiscard]] bool persistConfiguredState(const ConfiguredRenderStateStore& configuredState);
    [[nodiscard]] bool normalizeEffectStage(std::string effectId,
                                            std::vector<RenderEffectParameterDto> effectParameters,
                                            ConfiguredRenderEffectStage& normalizedStage) const;
    [[nodiscard]] bool normalizeEffectStages(std::vector<ConfiguredRenderEffectStage> effectStages,
                                             std::vector<ConfiguredRenderEffectStage>& normalizedStages) const;
    [[nodiscard]] bool canonicalizeParameterValue(const Render::EffectParameterDescriptor& descriptor,
                                                  const Render::EffectParameterValue& value,
                                                  Render::EffectParameterValue& normalizedValue) const;
    [[nodiscard]] std::vector<std::string> resolveSegmentMutationTargets(std::string_view segmentKey) const;
    [[nodiscard]] ConfiguredRenderSegmentState toConfiguredRenderSegment(const SegmentRenderStateConfig& config) const;
    [[nodiscard]] SegmentRenderStateConfig
    toSegmentRenderStateConfig(const ConfiguredRenderSegmentState& segment) const;

    ConfigurationManager& configurationManager_;
    const EffectManager* effectManager_ = nullptr;
    IRenderCommandQueue* renderCommandQueue_ = nullptr;
    OutputsConfig outputsConfig_{};
    SegmentConfig segmentConfig_{};
    ConfiguredRenderStateStore configuredState_{};
    bool initialized_ = false;
};

} // namespace PicoLED