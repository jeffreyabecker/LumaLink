#pragma once

#include <optional>
#include <span>
#include <string_view>

#include "config/RenderingConfigs.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/ConfiguredRenderStateStore.h"
#include "kernel/EffectRegistration.h"
#include "kernel/IFindEffectRegistrations.h"
#include "render/RenderCommandQueue.h"

namespace lumalink
{

class RenderingManager;
class OutputFactory;

class RenderingManager
{
  public:
    explicit RenderingManager(ConfigurationManager& configurationManager);

    void bindEffectManager(const IFindEffectRegistrations& effectManager);
    void bindOutputFactory(const OutputFactory& outputFactory);
    void bindRenderCommandQueue(IRenderCommandQueue& renderCommandQueue);
    bool begin();
     bool ready() const;

     bool addOutput(OutputDefinition outputConfig);
     bool removeOutput(std::string_view outputKey);
     bool addSegmentDefinition(SegmentDefinitionConfig segmentDefinition);
     bool removeSegmentDefinition(std::string_view segmentKey);
     bool upsertSegment(ConfiguredRenderSegmentState segment);
     bool removeSegment(std::string_view segmentKey);
     bool clear();
     bool setSegmentEnabled(std::string_view segmentKey, bool enabled);
     bool setSegmentRenderMode(std::string_view segmentKey, SegmentRenderMode renderMode);
     bool setSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                         std::vector<RenderPaletteParameterDto> paletteParameters = {});
     bool setSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex,
                                             ConfiguredRenderEffectStage effectStage);
     bool removeSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex);
     bool setSegmentEffectStages(std::string_view segmentKey,
                                              std::vector<ConfiguredRenderEffectStage> effectStages);
     bool setSegmentDisplay(std::string_view segmentKey, std::vector<lw::Color> colors);
     bool stageSegment(ConfiguredRenderSegmentState segment);
     bool stageRemoveSegment(std::string_view segmentKey);
     bool stageClearSegments();
     bool stageSegmentEnabled(std::string_view segmentKey, bool enabled);
     bool stageSegmentRenderMode(std::string_view segmentKey, SegmentRenderMode renderMode);
     bool stageSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                           std::vector<RenderPaletteParameterDto> paletteParameters = {});
     bool stageSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex,
                                               ConfiguredRenderEffectStage effectStage);
     bool stageRemoveSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex);
     bool stageSegmentEffectStages(std::string_view segmentKey,
                                                std::vector<ConfiguredRenderEffectStage> effectStages);
     bool applyStagedSegments();
     bool discardStagedSegments();
     bool hasStagedSegments() const { return stagedState_.has_value(); }
     uint32_t stagedStateVersion() const
    {
        return stagedState_.has_value() ? stagedState_->stateVersion() : configuredState_.stateVersion();
    }
     bool setGlobalLightEnabled(bool enabled);
     bool setGlobalBrightness(lw::Color::ComponentType brightness);
     uint32_t stateVersion() const;
     uint32_t globalLightStateVersion() const { return globalLightStateVersion_; }
     bool globalLightEnabled() const { return globalLightEnabled_; }
     lw::Color::ComponentType globalBrightness() const { return globalBrightness_; }
     const OutputsConfig& outputsConfig() const { return outputsConfig_; }
     const SegmentConfig& segmentConfig() const { return segmentConfig_; }
     std::span<const ConfiguredRenderSegmentState> configuredSegments() const
    {
        return configuredState_.segments();
    }
     std::span<const ConfiguredRenderSegmentState> effectiveSegments() const
    {
        return stagedState_.has_value() ? std::span<const ConfiguredRenderSegmentState>(stagedState_->segments())
                                        : std::span<const ConfiguredRenderSegmentState>(configuredState_.segments());
    }

  private:
     uint32_t outputGeneration() const;
     uint32_t mappingGeneration() const;
     bool hasOutputDefinition(std::string_view outputKey) const;
     bool hasSegmentDefinition(std::string_view segmentKey) const;
     bool segmentDefinitionReferencesKnownOutputs(const SegmentDefinitionConfig& definition) const;
    void removeSegmentsMappedToOutput(std::string_view outputKey, SegmentConfig& segmentConfig,
                                      ConfiguredRenderStateStore& configuredState) const;
    void publishFullState();
    void appendSegmentSnapshot(const ConfiguredRenderSegmentState& segment, RenderCommandBatch& commands) const;
    void publishConfiguredSegmentChanges(const std::vector<ConfiguredRenderSegmentState>& previousSegments,
                                         const std::vector<ConfiguredRenderSegmentState>& currentSegments);
     bool persistConfiguredState(const ConfiguredRenderStateStore& configuredState);
     bool normalizeEffectStage(std::string effectId,
                                            std::vector<RenderEffectParameterDto> effectParameters,
                                            ConfiguredRenderEffectStage& normalizedStage) const;
     bool normalizeEffectStages(std::vector<ConfiguredRenderEffectStage> effectStages,
                                             std::vector<ConfiguredRenderEffectStage>& normalizedStages) const;
     bool canonicalizeParameterValue(const render::EffectParameterDescriptor& descriptor,
                                                  const render::EffectParameterValue& value,
                                                  render::EffectParameterValue& normalizedValue) const;
     std::vector<std::string> resolveSegmentMutationTargets(std::string_view segmentKey) const;
     ConfiguredRenderSegmentState toConfiguredRenderSegment(const SegmentRenderStateConfig& config) const;
     SegmentRenderStateConfig
    toSegmentRenderStateConfig(const ConfiguredRenderSegmentState& segment) const;

    ConfigurationManager& configurationManager_;
    const IFindEffectRegistrations* effectManager_ = nullptr;
    const OutputFactory* outputFactory_ = nullptr;
    IRenderCommandQueue* renderCommandQueue_ = nullptr;
    OutputsConfig outputsConfig_{};
    SegmentConfig segmentConfig_{};
    ConfiguredRenderStateStore configuredState_{};
    std::optional<ConfiguredRenderStateStore> stagedState_{};
    uint32_t globalLightStateVersion_ = 0;
    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
    bool initialized_ = false;
};

} // namespace lumalink