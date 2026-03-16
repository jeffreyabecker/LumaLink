#pragma once

#include <span>
#include <string_view>

#include "control/CommandBus.h"
#include "control/ControlCatalogProvider.h"
#include "control/ControlDispatcher.h"
#include "control/QueryBus.h"
#include "control/contracts/rendering/RenderingControlContracts.h"
#include "config/RenderingConfigs.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/ConfiguredRenderStateStore.h"
#include "kernel/EffectRegistration.h"
#include "render/RenderCommandQueue.h"

namespace PicoLED
{

class RenderingManager;

namespace MsgBus
{
class MessageBus;

namespace Rendering
{
[[nodiscard]] bool registerRenderingMessages(MessageBus& messageBus, RenderingManager& renderingManager);
}
}

using MessageBus = MsgBus::MessageBus;

class EffectManager;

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
    [[nodiscard]] bool upsertSegmentState(std::string_view segmentKey);
    [[nodiscard]] bool removeSegmentState(std::string_view segmentKey);
    [[nodiscard]] bool upsertSegment(ConfiguredRenderSegmentState segment);
    [[nodiscard]] bool removeSegment(std::string_view segmentKey);
    [[nodiscard]] bool clear();
    [[nodiscard]] bool setSegmentRenderMode(std::string_view segmentKey, SegmentRenderMode renderMode);
    [[nodiscard]] bool setSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                         std::vector<RenderPaletteParameterDto> paletteParameters = {});
    [[nodiscard]] bool setSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex,
                                             ConfiguredRenderEffectStage effectStage);
    [[nodiscard]] bool removeSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex);
    [[nodiscard]] bool setSegmentEffectStages(std::string_view segmentKey,
                                              std::vector<ConfiguredRenderEffectStage> effectStages);
    [[nodiscard]] bool setSegmentDisplay(std::string_view segmentKey, std::vector<Color> colors);
    [[nodiscard]] bool registerControlHandlers(CommandBus& commands, QueryBus& queries, std::string_view owner);
    [[nodiscard]] bool registerControlCatalog(ControlCatalogProvider& catalog, std::string_view provider) const;
    [[nodiscard]] bool registerControlDispatcher(ControlDispatcher& dispatcher, std::string_view provider) const;
    [[nodiscard]] uint32_t stateVersion() const;
    [[nodiscard]] std::optional<OutputConfig> findConfiguredOutput(std::string_view outputKey) const;
    [[nodiscard]] std::optional<SegmentDefinitionConfig>
    findConfiguredSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] std::optional<SegmentRenderStateConfig> findConfiguredSegmentState(std::string_view segmentKey) const;

  private:
    class OutputQueryHandler;
    class SegmentDefinitionQueryHandler;
    class SegmentStateQueryHandler;
    class AddOutputCommandHandler;
    class RemoveOutputCommandHandler;
    class AddSegmentDefinitionCommandHandler;
    class RemoveSegmentDefinitionCommandHandler;
    class UpsertSegmentStateCommandHandler;
    class RemoveSegmentStateCommandHandler;
    class SetSegmentRenderModeCommandHandler;
    class SetSegmentPaletteCommandHandler;
    class SetSegmentEffectStageCommandHandler;
    class RemoveSegmentEffectStageCommandHandler;
    class SetSegmentEffectStagesCommandHandler;
    class SetSegmentDisplayCommandHandler;

    void bindControlHandlers();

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

    friend bool MsgBus::Rendering::registerRenderingMessages(MessageBus& messageBus, RenderingManager& renderingManager);

    ConfigurationManager& configurationManager_;
    const EffectManager* effectManager_ = nullptr;
    IRenderCommandQueue* renderCommandQueue_ = nullptr;
    OutputQueryHandler* outputQueryHandler_ = nullptr;
    SegmentDefinitionQueryHandler* segmentDefinitionQueryHandler_ = nullptr;
    SegmentStateQueryHandler* segmentStateQueryHandler_ = nullptr;
    AddOutputCommandHandler* addOutputCommandHandler_ = nullptr;
    RemoveOutputCommandHandler* removeOutputCommandHandler_ = nullptr;
    AddSegmentDefinitionCommandHandler* addSegmentDefinitionCommandHandler_ = nullptr;
    RemoveSegmentDefinitionCommandHandler* removeSegmentDefinitionCommandHandler_ = nullptr;
    UpsertSegmentStateCommandHandler* upsertSegmentStateCommandHandler_ = nullptr;
    RemoveSegmentStateCommandHandler* removeSegmentStateCommandHandler_ = nullptr;
    SetSegmentRenderModeCommandHandler* setSegmentRenderModeCommandHandler_ = nullptr;
    SetSegmentPaletteCommandHandler* setSegmentPaletteCommandHandler_ = nullptr;
    SetSegmentEffectStageCommandHandler* setSegmentEffectStageCommandHandler_ = nullptr;
    RemoveSegmentEffectStageCommandHandler* removeSegmentEffectStageCommandHandler_ = nullptr;
    SetSegmentEffectStagesCommandHandler* setSegmentEffectStagesCommandHandler_ = nullptr;
    SetSegmentDisplayCommandHandler* setSegmentDisplayCommandHandler_ = nullptr;
    OutputsConfig outputsConfig_{};
    SegmentConfig segmentConfig_{};
    ConfiguredRenderStateStore configuredState_{};
    bool initialized_ = false;
};

} // namespace PicoLED