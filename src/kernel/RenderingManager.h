#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/RenderingConfigs.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectRegistration.h"
#include "kernel/IFindEffectRegistrations.h"
#include "kernel/ThreadSafeQueue.h"
#include "render/RenderCommand.h"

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
    void bindRenderCommandQueue(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue);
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
    const OutputsConfig& outputsConfig() const { return outputsConfig_; }
    const SegmentConfig& segmentConfig() const { return segmentConfig_; }
    std::span<const ConfiguredRenderSegmentState> configuredSegments() const { return configuredSegments_; }

  private:
    bool hasOutputDefinition(std::string_view outputKey) const;
    bool hasSegmentDefinition(std::string_view segmentKey) const;
    bool segmentDefinitionReferencesKnownOutputs(const SegmentDefinitionConfig& definition) const;
    bool shouldPublishRuntimeSegment(std::string_view segmentKey) const;
    void removeSegmentsMappedToOutput(std::string_view outputKey, SegmentConfig& segmentConfig,
                                      std::vector<ConfiguredRenderSegmentState>& configuredSegments) const;
    void publishFullState();
    void appendSegmentSnapshot(const ConfiguredRenderSegmentState& segment, RenderCommandBatch& commands) const;
    void publishConfiguredSegmentChange(const ConfiguredRenderSegmentState* previousSegment,
                                        const ConfiguredRenderSegmentState* currentSegment);
    bool persistConfiguredState(std::span<const ConfiguredRenderSegmentState> configuredSegments);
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
    ThreadSafeQueue<RenderCommandBatch>* renderCommandQueue_ = nullptr;
    OutputsConfig outputsConfig_{};
    SegmentConfig segmentConfig_{};
    std::vector<ConfiguredRenderSegmentState> configuredSegments_{};
    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
    bool initialized_ = false;
};

} // namespace lumalink