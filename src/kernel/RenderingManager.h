#pragma once

#include <span>
#include <string_view>

#include "config/RenderStateConfig.h"
#include "config/OutputsConfig.h"
#include "config/SegmentConfig.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectRegistration.h"
#include "render/RenderCommandQueue.h"
#include "render/ConfiguredRenderStateStore.h"

namespace PicoLED
{

class EffectManager;

class RenderingManager
{
  public:
    explicit RenderingManager(ConfigurationManager& configurationManager);

    void bindEffectManager(const EffectManager& effectManager);
    void bindRenderCommandQueue(IRenderCommandQueue& renderCommandQueue);
    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] ConfiguredRenderStateSnapshot snapshot() const;
    [[nodiscard]] RenderStateConfig renderStateConfig() const;
    [[nodiscard]] const OutputsConfig& outputsConfig() const;
    [[nodiscard]] const SegmentConfig& segmentConfig() const;

    [[nodiscard]] bool upsertSegment(ConfiguredRenderSegmentState segment);
    [[nodiscard]] bool removeSegment(std::string_view segmentKey);
    [[nodiscard]] bool clear();
    [[nodiscard]] bool setSegmentRenderMode(std::string_view segmentKey, SegmentRenderMode renderMode);
    [[nodiscard]] bool setSegmentPalette(std::string_view segmentKey, PaletteSourceConfig paletteSource);
    [[nodiscard]] bool setSegmentEffect(std::string_view segmentKey, std::string effectId,
                                        std::vector<RenderEffectParameterDto> effectParameters = {});
    [[nodiscard]] bool setSegmentOverlay(std::string_view segmentKey, std::string overlayId,
                                         std::vector<RenderEffectParameterDto> overlayParameters = {});
    [[nodiscard]] bool setSegmentDisplay(std::string_view segmentKey, std::vector<Color> colors);
    [[nodiscard]] bool replaceRenderStateConfig(RenderStateConfig renderStateConfig);
    [[nodiscard]] bool replaceOutputsConfig(OutputsConfig outputsConfig);
    [[nodiscard]] bool replaceSegmentConfig(SegmentConfig segmentConfig);
    [[nodiscard]] bool setTopologyGenerations(uint32_t outputGeneration, uint32_t mappingGeneration);

  private:
    [[nodiscard]] bool hasOutputDefinition(std::string_view outputKey) const;
    [[nodiscard]] bool hasSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] bool segmentDefinitionReferencesKnownOutputs(const SegmentDefinitionConfig& definition) const;
    void removeSegmentsMappedToOutput(std::string_view outputKey, SegmentConfig& segmentConfig,
                                      ConfiguredRenderStateStore& configuredState) const;
    void publishFullState();
    void appendSegmentSnapshot(const ConfiguredRenderSegmentState& segment, RenderCommandBatch& commands) const;
    void publishConfiguredSegmentChanges(const ConfiguredRenderStateSnapshot& previousSnapshot,
                                         const ConfiguredRenderStateSnapshot& currentSnapshot);
    [[nodiscard]] bool persistConfiguredState(const ConfiguredRenderStateSnapshot& snapshot);
    [[nodiscard]] bool normalizeEffectAssignment(std::string effectId,
                                                 std::vector<RenderEffectParameterDto> effectParameters,
                                                 ConfiguredRenderEffectAssignment& normalizedAssignment) const;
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
    uint32_t outputGeneration_ = 0;
    uint32_t mappingGeneration_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED