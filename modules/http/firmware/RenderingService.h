#pragma once

#include <span>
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
    const TValue* value = nullptr;
};

struct RenderingOutputsView
{
    std::span<const OutputDefinition> outputs{};
};

struct RenderingSegmentDefinitionsView
{
    std::span<const SegmentDefinitionConfig> definitions{};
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
    [[nodiscard]] RenderingLookupResult<SegmentDefinitionConfig>
    findSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] RenderingSegmentDefinitionsView listSegmentDefinitions() const;
    [[nodiscard]] const ConfiguredRenderSegmentState* findConfiguredSegment(std::string_view segmentKey) const;
    [[nodiscard]] bool isSegmentKeyAllowed(std::string_view segmentKey) const;

    [[nodiscard]] RenderingMutationResult deleteOutput(std::string_view outputKey) const;
    [[nodiscard]] RenderingMutationResult upsertOutput(OutputDefinition output) const;
    [[nodiscard]] RenderingMutationResult deleteSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] RenderingMutationResult upsertSegmentDefinition(SegmentDefinitionConfig segment) const;

  private:
    [[nodiscard]] const OutputDefinition* findOutputDefinition(std::string_view outputKey) const;
    [[nodiscard]] const SegmentDefinitionConfig* findSegmentDefinitionConfig(std::string_view segmentKey) const;

    RenderingManager& renderingManager_;
    const ICreateRenderingResources& renderingResources_;
};

} // namespace lumalink::module::http