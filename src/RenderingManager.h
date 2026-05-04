#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ConfigurationManager.h"
#include "modules/effects_core/firmware/CatalogTypes.h"
#include "ICreateRenderingResources.h"
#include "OutputDefinitionStore.h"
#include "SegmentDefinitionStore.h"
#include "SegmentRenderingStore.h"
#include "ThreadSafeQueue.h"
#include "render/RenderCommand.h"

namespace lumalink
{

class RenderingManager;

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

    [[nodiscard]] std::vector<OutputDefinition> listOutputs() const { return outputStore_.list(); }
    [[nodiscard]] std::optional<OutputDefinition> findOutputByKey(std::string_view outputKey) const;
    [[nodiscard]] std::vector<SegmentDefinition> listSegmentDefinitions() const
    {
        return segmentDefinitionStore_.list();
    }
    [[nodiscard]] std::optional<SegmentDefinition> findSegmentDefinitionByKey(std::string_view segmentKey) const;
    [[nodiscard]] std::optional<SegmentRendering> findConfiguredSegmentByKey(std::string_view segmentKey) const;
    [[nodiscard]] std::vector<std::string> listActiveConfiguredSegmentKeys() const;
    [[nodiscard]] bool isSegmentKeyAllowed(std::string_view segmentKey) const;

  private:
    bool hasOutputDefinition(std::string_view outputKey) const;
    bool hasSegmentDefinition(std::string_view segmentKey) const;
    bool segmentDefinitionReferencesKnownOutputs(const SegmentDefinition& definition) const;
    bool shouldPublishRuntimeSegment(std::string_view segmentKey) const;
    void publishFullState();
    void appendSegmentSnapshot(const SegmentRendering& segment, RenderCommandBatch& commands) const;
    void publishConfiguredSegmentChange(const SegmentRendering* previousSegment,
                                        const SegmentRendering* currentSegment);
    bool normalizeEffectStage(std::string effectId, JsonDocument effectParameters, EffectStage& normalizedStage) const;
    bool normalizeEffectStages(std::vector<EffectStage> effectStages, std::vector<EffectStage>& normalizedStages) const;

    ConfigurationManager& configurationManager_;
    ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue_;
    OutputDefinitionStore outputStore_;
    SegmentDefinitionStore segmentDefinitionStore_;
    SegmentRenderingStore segmentRenderingStore_;
    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
    bool initialized_ = false;
};

} // namespace lumalink