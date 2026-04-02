#pragma once

#include <optional>
#include <span>
#include <string_view>

#include "config/RenderingConfigs.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/ConfiguredRenderStateStore.h"
#include "kernel/EffectRegistration.h"
#include "render/RenderCommandQueue.h"

namespace PicoLED
{

class RenderingManager;
class OutputFactory;

namespace MsgBus
{
class MessageBus;

namespace Rendering
{
[[nodiscard]] bool registerRenderingMessages(MessageBus& messageBus, RenderingManager& renderingManager,
                                             const OutputFactory& outputFactory);
}
} // namespace MsgBus

using MessageBus = MsgBus::MessageBus;

class EffectManager;

class RenderingManager
{
  public:
    explicit RenderingManager(ConfigurationManager& configurationManager);

    void bindEffectManager(const EffectManager& effectManager);
    void bindOutputFactory(const OutputFactory& outputFactory);
    void bindRenderCommandQueue(IRenderCommandQueue& renderCommandQueue);
    bool begin();
    [[nodiscard]] bool ready() const;

    [[nodiscard]] bool addOutput(OutputDefinition outputConfig);
    [[nodiscard]] bool removeOutput(std::string_view outputKey);
    [[nodiscard]] bool addSegmentDefinition(SegmentDefinitionConfig segmentDefinition);
    [[nodiscard]] bool removeSegmentDefinition(std::string_view segmentKey);
    [[nodiscard]] bool upsertSegment(ConfiguredRenderSegmentState segment);
    [[nodiscard]] bool removeSegment(std::string_view segmentKey);
    [[nodiscard]] bool clear();
    [[nodiscard]] bool setSegmentEnabled(std::string_view segmentKey, bool enabled);
    [[nodiscard]] bool setSegmentRenderMode(std::string_view segmentKey, SegmentRenderMode renderMode);
    [[nodiscard]] bool setSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                         std::vector<RenderPaletteParameterDto> paletteParameters = {});
    [[nodiscard]] bool setSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex,
                                             ConfiguredRenderEffectStage effectStage);
    [[nodiscard]] bool removeSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex);
    [[nodiscard]] bool setSegmentEffectStages(std::string_view segmentKey,
                                              std::vector<ConfiguredRenderEffectStage> effectStages);
    [[nodiscard]] bool setSegmentDisplay(std::string_view segmentKey, std::vector<Color> colors);
    [[nodiscard]] bool stageSegment(ConfiguredRenderSegmentState segment);
    [[nodiscard]] bool stageRemoveSegment(std::string_view segmentKey);
    [[nodiscard]] bool stageClearSegments();
    [[nodiscard]] bool stageSegmentEnabled(std::string_view segmentKey, bool enabled);
    [[nodiscard]] bool stageSegmentRenderMode(std::string_view segmentKey, SegmentRenderMode renderMode);
    [[nodiscard]] bool stageSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                           std::vector<RenderPaletteParameterDto> paletteParameters = {});
    [[nodiscard]] bool stageSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex,
                                               ConfiguredRenderEffectStage effectStage);
    [[nodiscard]] bool stageRemoveSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex);
    [[nodiscard]] bool stageSegmentEffectStages(std::string_view segmentKey,
                                                std::vector<ConfiguredRenderEffectStage> effectStages);
    [[nodiscard]] bool applyStagedSegments();
    [[nodiscard]] bool discardStagedSegments();
    [[nodiscard]] bool hasStagedSegments() const { return stagedState_.has_value(); }
    [[nodiscard]] uint32_t stagedStateVersion() const
    {
        return stagedState_.has_value() ? stagedState_->stateVersion() : configuredState_.stateVersion();
    }
    [[nodiscard]] bool setGlobalLightEnabled(bool enabled);
    [[nodiscard]] bool setGlobalBrightness(Color::ComponentType brightness);
    [[nodiscard]] uint32_t stateVersion() const;
    [[nodiscard]] uint32_t globalLightStateVersion() const { return globalLightStateVersion_; }
    [[nodiscard]] bool globalLightEnabled() const { return globalLightEnabled_; }
    [[nodiscard]] Color::ComponentType globalBrightness() const { return globalBrightness_; }
    [[nodiscard]] const OutputsConfig& outputsConfig() const { return outputsConfig_; }
    [[nodiscard]] const SegmentConfig& segmentConfig() const { return segmentConfig_; }
    [[nodiscard]] std::span<const ConfiguredRenderSegmentState> configuredSegments() const
    {
        return configuredState_.segments();
    }
    [[nodiscard]] std::span<const ConfiguredRenderSegmentState> effectiveSegments() const
    {
        return stagedState_.has_value() ? std::span<const ConfiguredRenderSegmentState>(stagedState_->segments())
                                        : std::span<const ConfiguredRenderSegmentState>(configuredState_.segments());
    }

  private:
    [[nodiscard]] uint32_t outputGeneration() const;
    [[nodiscard]] uint32_t mappingGeneration() const;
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

    friend bool MsgBus::Rendering::registerRenderingMessages(MessageBus& messageBus, RenderingManager& renderingManager,
                                                             const OutputFactory& outputFactory);

    ConfigurationManager& configurationManager_;
    const EffectManager* effectManager_ = nullptr;
    const OutputFactory* outputFactory_ = nullptr;
    IRenderCommandQueue* renderCommandQueue_ = nullptr;
    OutputsConfig outputsConfig_{};
    SegmentConfig segmentConfig_{};
    ConfiguredRenderStateStore configuredState_{};
    std::optional<ConfiguredRenderStateStore> stagedState_{};
    uint32_t globalLightStateVersion_ = 0;
    bool globalLightEnabled_ = true;
    Color::ComponentType globalBrightness_ = Color::MaxComponent;
    bool initialized_ = false;
};

} // namespace PicoLED