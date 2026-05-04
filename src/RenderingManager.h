#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "RenderingConfigs.h"
#include "ConfigurationManager.h"
#include "modules/effects_core/firmware/CatalogTypes.h"
#include "ICreateRenderingResources.h"
#include "ThreadSafeQueue.h"
#include "render/RenderCommand.h"

namespace lumalink
{

class RenderingManager;

struct ActiveConfiguredSegmentSummary
{
  std::string segmentKey{};

  bool operator==(const ActiveConfiguredSegmentSummary& other) const = default;
};

class RenderingManager
{
  public:
    explicit RenderingManager(ConfigurationManager& configurationManager,
                              ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue);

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

    [[nodiscard]] std::span<const OutputDefinition> listOutputs() const { return outputsConfig_.outputs; }
    [[nodiscard]] const OutputDefinition* findOutputByKey(std::string_view outputKey) const;
    [[nodiscard]] std::span<const SegmentDefinitionConfig> listSegmentDefinitions() const
    {
      return segmentConfig_.segments;
    }
    [[nodiscard]] const SegmentDefinitionConfig* findSegmentDefinitionByKey(std::string_view segmentKey) const;
    [[nodiscard]] const ConfiguredRenderSegmentState* findConfiguredSegmentByKey(std::string_view segmentKey) const;
    [[nodiscard]] std::vector<ActiveConfiguredSegmentSummary> listActiveConfiguredSegmentSummaries() const;
    [[nodiscard]] bool isSegmentKeyAllowed(std::string_view segmentKey) const;

    // Transitional raw-container accessors kept only while downstream callers migrate to explicit queries.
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
    bool normalizeEffectStage(std::string effectId, JsonDocument effectParameters,
                              ConfiguredRenderEffectStage& normalizedStage) const;
    bool normalizeEffectStages(std::vector<ConfiguredRenderEffectStage> effectStages,
                               std::vector<ConfiguredRenderEffectStage>& normalizedStages) const;
    ConfiguredRenderSegmentState toConfiguredRenderSegment(const SegmentRenderStateConfig& config) const;
    SegmentRenderStateConfig toSegmentRenderStateConfig(const ConfiguredRenderSegmentState& segment) const;

    ConfigurationManager& configurationManager_;
    ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue_;
    // Transitional resident caches for the staged residency refactor.
    // Keep them until query seams and mutation paths stop depending on full in-memory snapshots.
    OutputsConfig outputsConfig_{};
    SegmentConfig segmentConfig_{};
    std::vector<ConfiguredRenderSegmentState> configuredSegments_{};
    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
    bool initialized_ = false;
};

} // namespace lumalink