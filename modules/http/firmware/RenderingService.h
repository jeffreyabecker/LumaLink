#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/RenderingManager.h"
#include "module/OutputTypeDescriptor.h"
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
    RenderingService(RenderingManager& renderingManager, const IDescribeOutputTypes& outputFactory);

     uint32_t effectiveStateVersion() const;
     RenderingOutputsView listOutputs() const;
     RenderingOutputCapabilitiesView listOutputCapabilities() const;
     RenderingLookupResult<OutputDefinition> findOutput(std::string_view outputKey) const;
     RenderingLookupResult<SegmentDefinitionConfig>
    findSegmentDefinition(std::string_view segmentKey) const;
     RenderingSegmentDefinitionsView listSegmentDefinitions() const;
     const ConfiguredRenderSegmentState* findEffectiveSegment(std::string_view segmentKey) const;
     bool isSegmentKeyAllowed(std::string_view segmentKey) const;

     RenderingMutationResult deleteOutput(std::string_view outputKey) const;
     RenderingMutationResult upsertOutput(OutputDefinition output) const;
     RenderingMutationResult deleteSegmentDefinition(std::string_view segmentKey) const;
     RenderingMutationResult upsertSegmentDefinition(SegmentDefinitionConfig segment) const;

  private:
     const OutputDefinition* findOutputDefinition(std::string_view outputKey) const;
     const SegmentDefinitionConfig* findSegmentDefinitionConfig(std::string_view segmentKey) const;

    RenderingManager& renderingManager_;
    const IDescribeOutputTypes& outputFactory_;
};

} // namespace lumalink::module::http