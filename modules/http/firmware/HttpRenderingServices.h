#pragma once

#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "kernel/RenderingManager.h"
#include "render/OutputFactory.h"

namespace PicoLED
{

enum class HttpRenderingLookupOutcome
{
    Ok,
    NotFound
};

enum class HttpRenderingMutationOutcome
{
    Created,
    Updated,
    Deleted,
    Applied,
    Discarded,
    NoChange,
    InvalidRequest,
    NotFound,
    Conflict
};

template <typename TValue> struct HttpRenderingLookupResult
{
    HttpRenderingLookupOutcome outcome = HttpRenderingLookupOutcome::NotFound;
    uint32_t stateVersion = 0;
    const TValue* value = nullptr;
};

struct HttpRenderingOutputsView
{
    uint32_t stateVersion = 0;
    std::span<const OutputDefinition> outputs{};
};

struct HttpRenderingSegmentDefinitionsView
{
    uint32_t stateVersion = 0;
    std::span<const SegmentDefinitionConfig> definitions{};
};

struct HttpRenderingSegmentStatesView
{
    uint32_t stateVersion = 0;
    std::span<const ConfiguredRenderSegmentState> segments{};
};

struct HttpRenderingMutationResult
{
    HttpRenderingMutationOutcome outcome = HttpRenderingMutationOutcome::Conflict;
    uint32_t stateVersion = 0;
    std::optional<uint32_t> previousStateVersion = std::nullopt;
};

class HttpRenderingReadService
{
  public:
    HttpRenderingReadService(const RenderingManager& renderingManager, const OutputFactory& outputFactory);

    [[nodiscard]] const OutputFactory& outputFactory() const;
    [[nodiscard]] HttpRenderingOutputsView listOutputs() const;
    [[nodiscard]] HttpRenderingLookupResult<OutputDefinition> findOutput(std::string_view outputKey) const;
    [[nodiscard]] HttpRenderingLookupResult<SegmentDefinitionConfig>
    findSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] HttpRenderingSegmentDefinitionsView listSegmentDefinitions() const;
    [[nodiscard]] HttpRenderingSegmentStatesView listSegmentStates() const;
    [[nodiscard]] HttpRenderingLookupResult<ConfiguredRenderSegmentState>
    findSegmentState(std::string_view segmentKey) const;

  private:
    const RenderingManager& renderingManager_;
    const OutputFactory& outputFactory_;
};

class HttpRenderingMutationService
{
  public:
    explicit HttpRenderingMutationService(RenderingManager& renderingManager);

    [[nodiscard]] HttpRenderingMutationResult deleteOutput(std::string_view outputKey) const;
    [[nodiscard]] HttpRenderingMutationResult upsertOutput(OutputDefinition output) const;
    [[nodiscard]] HttpRenderingMutationResult deleteSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] HttpRenderingMutationResult upsertSegmentDefinition(SegmentDefinitionConfig segment) const;
    [[nodiscard]] HttpRenderingMutationResult upsertSegmentState(std::string_view segmentKey) const;
    [[nodiscard]] HttpRenderingMutationResult deleteSegmentState(std::string_view segmentKey) const;
    [[nodiscard]] HttpRenderingMutationResult updateSegmentRenderMode(std::string_view segmentKey,
                                                                      SegmentRenderMode renderMode) const;
    [[nodiscard]] HttpRenderingMutationResult updateSegmentEnabled(std::string_view segmentKey, bool enabled) const;
    [[nodiscard]] HttpRenderingMutationResult
    updateSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                         std::vector<RenderPaletteParameterDto> paletteParameters) const;
    [[nodiscard]] HttpRenderingMutationResult updateSegmentDisplay(std::string_view segmentKey,
                                                                   std::vector<Color> colors) const;
    [[nodiscard]] HttpRenderingMutationResult
    replaceSegmentEffectStages(std::string_view segmentKey,
                               std::vector<ConfiguredRenderEffectStage> effectStages) const;
    [[nodiscard]] HttpRenderingMutationResult deleteSegmentEffectStage(std::string_view segmentKey,
                                                                       uint32_t stageIndex) const;
    [[nodiscard]] HttpRenderingMutationResult updateSegmentEffectStage(std::string_view segmentKey, uint32_t stageIndex,
                                                                       ConfiguredRenderEffectStage effectStage) const;
    [[nodiscard]] HttpRenderingMutationResult applyDraft() const;
    [[nodiscard]] HttpRenderingMutationResult discardDraft() const;

  private:
    RenderingManager& renderingManager_;
};

} // namespace PicoLED