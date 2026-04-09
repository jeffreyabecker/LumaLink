#pragma once

#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "kernel/RenderingManager.h"
#include "render/OutputFactory.h"

namespace lumalink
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

  private:
    RenderingManager& renderingManager_;
};

} // namespace lumalink