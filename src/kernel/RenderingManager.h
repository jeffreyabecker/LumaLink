#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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
    bool setGlobalLightEnabled(bool enabled);
    bool setGlobalBrightness(lw::Color::ComponentType brightness);
    bool globalLightEnabled() const { return globalLightEnabled_; }
    lw::Color::ComponentType globalBrightness() const { return globalBrightness_; }
    uint32_t configuredSegmentVersion() const { return configuredState_.stateVersion(); }
    uint32_t outputVersion() const { return configuredState_.outputGeneration(); }
    uint32_t segmentDefinitionVersion() const { return configuredState_.mappingGeneration(); }
    uint32_t globalLightVersion() const { return globalLightStateVersion_; }
    const OutputsConfig& outputsConfig() const { return outputsConfig_; }
    const SegmentConfig& segmentConfig() const { return segmentConfig_; }
    std::span<const ConfiguredRenderSegmentState> configuredSegments() const { return configuredState_.segments(); }

  private:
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
    bool normalizeEffectStage(std::string effectId, std::vector<RenderEffectParameterDto> effectParameters,
                              ConfiguredRenderEffectStage& normalizedStage) const;
    bool normalizeEffectStages(std::vector<ConfiguredRenderEffectStage> effectStages,
                               std::vector<ConfiguredRenderEffectStage>& normalizedStages) const;
    bool canonicalizeParameterValue(const render::EffectParameterDescriptor& descriptor,
                                    const render::EffectParameterValue& value,
                                    render::EffectParameterValue& normalizedValue) const;
    ConfiguredRenderSegmentState toConfiguredRenderSegment(const SegmentRenderStateConfig& config) const;
    SegmentRenderStateConfig toSegmentRenderStateConfig(const ConfiguredRenderSegmentState& segment) const;

    ConfigurationManager& configurationManager_;
    const IFindEffectRegistrations* effectManager_ = nullptr;
    const OutputFactory* outputFactory_ = nullptr;
    IRenderCommandQueue* renderCommandQueue_ = nullptr;
    OutputsConfig outputsConfig_{};
    SegmentConfig segmentConfig_{};
    ConfiguredRenderStateStore configuredState_{};
    uint32_t globalLightStateVersion_ = 0;
    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
    bool initialized_ = false;
};

} // namespace lumalink