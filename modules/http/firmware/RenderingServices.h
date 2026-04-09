#pragma once

#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "kernel/RenderingManager.h"
#include "render/OutputFactory.h"

namespace lumalink::module::http
{

enum class RenderingLookupOutcome
{
    Ok,
    NotFound
};

enum class RenderingMutationOutcome
{
    Created,
    Updated,
    Deleted,
    InvalidRequest,
    NotFound,
    Conflict
};

template <typename TValue> struct RenderingLookupResult
{
    RenderingLookupOutcome outcome = RenderingLookupOutcome::NotFound;
    uint32_t stateVersion = 0;
    const TValue* value = nullptr;
};

struct RenderingOutputsView
{
    uint32_t stateVersion = 0;
    std::span<const OutputDefinition> outputs{};
};

struct RenderingSegmentDefinitionsView
{
    uint32_t stateVersion = 0;
    std::span<const SegmentDefinitionConfig> definitions{};
};

struct RenderingMutationResult
{
    RenderingMutationOutcome outcome = RenderingMutationOutcome::Conflict;
    uint32_t stateVersion = 0;
    std::optional<uint32_t> previousStateVersion = std::nullopt;
};

class RenderingReadService
{
  public:
    RenderingReadService(const RenderingManager& renderingManager, const OutputFactory& outputFactory);

    [[nodiscard]] const OutputFactory& outputFactory() const;
    [[nodiscard]] RenderingOutputsView listOutputs() const;
    [[nodiscard]] RenderingLookupResult<OutputDefinition> findOutput(std::string_view outputKey) const;
    [[nodiscard]] RenderingLookupResult<SegmentDefinitionConfig>
    findSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] RenderingSegmentDefinitionsView listSegmentDefinitions() const;

  private:
    const RenderingManager& renderingManager_;
    const OutputFactory& outputFactory_;
};

class RenderingMutationService
{
  public:
    explicit RenderingMutationService(RenderingManager& renderingManager);

    [[nodiscard]] RenderingMutationResult deleteOutput(std::string_view outputKey) const;
    [[nodiscard]] RenderingMutationResult upsertOutput(OutputDefinition output) const;
    [[nodiscard]] RenderingMutationResult deleteSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] RenderingMutationResult upsertSegmentDefinition(SegmentDefinitionConfig segment) const;

  private:
    RenderingManager& renderingManager_;
};

} // namespace lumalink::module::http