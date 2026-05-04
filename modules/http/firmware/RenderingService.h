#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "RenderingManager.h"
#include "ICreateRenderingResources.h"
#include "module/OutputTypeDescriptor.h"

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
    std::optional<TValue> value{};
};

struct RenderingOutputsView
{
    std::vector<OutputDefinition> outputs{};
};

struct RenderingSegmentDefinitionsView
{
    std::vector<SegmentDefinition> definitions{};
};

struct RenderingMutationResult
{
    RenderingMutationOutcome outcome = RenderingMutationOutcome::Conflict;
};

struct RenderingOutputCapabilityItem
{
    std::string type;
    std::string description;
    size_t configSchemaIndex = 0;
};

struct RenderingOutputCapabilitiesView
{
    std::vector<RenderingOutputCapabilityItem> items{};
    std::vector<JsonDocument> configSchemas{};
};

class RenderingService
{
  public:
    RenderingService(RenderingManager& renderingManager, const ICreateRenderingResources& renderingResources);

    [[nodiscard]] RenderingOutputsView listOutputs() const;
    [[nodiscard]] RenderingOutputCapabilitiesView listOutputCapabilities() const;
    [[nodiscard]] RenderingLookupResult<OutputDefinition> findOutput(std::string_view outputKey) const;
    [[nodiscard]] RenderingLookupResult<SegmentDefinition>
    findSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] RenderingSegmentDefinitionsView listSegmentDefinitions() const;
    [[nodiscard]] std::optional<SegmentRendering> findConfiguredSegment(std::string_view segmentKey) const;
    [[nodiscard]] bool isSegmentKeyAllowed(std::string_view segmentKey) const;

    [[nodiscard]] RenderingMutationResult deleteOutput(std::string_view outputKey) const;
    [[nodiscard]] RenderingMutationResult upsertOutput(OutputDefinition output) const;
    [[nodiscard]] RenderingMutationResult deleteSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] RenderingMutationResult upsertSegmentDefinition(SegmentDefinition segment) const;

  private:
        [[nodiscard]] std::optional<OutputDefinition> findOutputDefinition(std::string_view outputKey) const;
        [[nodiscard]] std::optional<SegmentDefinition> findSegmentDefinitionConfig(std::string_view segmentKey) const;

    RenderingManager& renderingManager_;
    const ICreateRenderingResources& renderingResources_;
};

} // namespace lumalink::module::http