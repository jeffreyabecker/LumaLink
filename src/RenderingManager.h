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
    bool addSegmentDefinition(SegmentDefinition segmentDefinition);
    bool removeSegmentDefinition(std::string_view segmentKey);

    bool upsertSegment(SegmentRendering segment);
    bool removeSegment(std::string_view segmentKey);
    bool setGlobalLightEnabled(bool enabled);
    bool setGlobalBrightness(lw::Color::ComponentType brightness);
    bool globalLightEnabled() const { return globalLightEnabled_; }
    lw::Color::ComponentType globalBrightness() const { return globalBrightness_; }

    [[nodiscard]] std::span<const OutputDefinition> listOutputs() const { return outputsConfig_.outputs; }
    [[nodiscard]] const OutputDefinition* findOutputByKey(std::string_view outputKey) const;
    [[nodiscard]] std::span<const SegmentDefinition> listSegmentDefinitions() const
    {
      return segmentConfig_.segments;
    }
    [[nodiscard]] const SegmentDefinition* findSegmentDefinitionByKey(std::string_view segmentKey) const;
    [[nodiscard]] const SegmentRendering* findConfiguredSegmentByKey(std::string_view segmentKey) const;
    [[nodiscard]] std::vector<ActiveConfiguredSegmentSummary> listActiveConfiguredSegmentSummaries() const;
    [[nodiscard]] bool isSegmentKeyAllowed(std::string_view segmentKey) const;

    // Transitional raw-container accessors kept only while downstream callers migrate to explicit queries.
    const OutputsConfig& outputsConfig() const { return outputsConfig_; }
    const SegmentsConfig& segmentConfig() const { return segmentConfig_; }

  private:
    bool hasOutputDefinition(std::string_view outputKey) const;
    bool hasSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] std::vector<SegmentRendering> loadConfiguredSegmentsFromPersistence() const;
    void rebuildActiveConfiguredSegmentIndex(std::span<const SegmentRendering> configuredSegments);
    bool segmentDefinitionReferencesKnownOutputs(const SegmentDefinition& definition) const;
    bool shouldPublishRuntimeSegment(std::string_view segmentKey) const;
    void removeSegmentsMappedToOutput(std::string_view outputKey, SegmentsConfig& segmentConfig,
                                      std::vector<SegmentRendering>& configuredSegments) const;
    void publishFullState();
    void appendSegmentSnapshot(const SegmentRendering& segment, RenderCommandBatch& commands) const;
    void publishConfiguredSegmentChange(const SegmentRendering* previousSegment,
                                        const SegmentRendering* currentSegment);
    bool persistConfiguredState(std::span<const SegmentRendering> configuredSegments);
    bool normalizeEffectStage(std::string effectId, JsonDocument effectParameters,
                              EffectStage& normalizedStage) const;
    bool normalizeEffectStages(std::vector<EffectStage> effectStages,
                               std::vector<EffectStage>& normalizedStages) const;

    ConfigurationManager& configurationManager_;
    ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue_;
    // Transitional resident caches for the staged residency refactor.
    // Keep them until query seams and mutation paths stop depending on full in-memory snapshots.
    OutputsConfig outputsConfig_{};
    SegmentsConfig segmentConfig_{};
    std::vector<ActiveConfiguredSegmentSummary> activeConfiguredSegments_{};
    mutable std::optional<SegmentRendering> configuredSegmentScratch_{};
    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
    bool initialized_ = false;
};

} // namespace lumalink