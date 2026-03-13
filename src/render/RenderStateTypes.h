#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "render/BaseEffect.h"

namespace PicoLED
{

enum class RenderStateChange : uint32_t
{
    None = 0,
    SegmentAdded = 1U << 0,
    SegmentRemoved = 1U << 1,
    Enabled = 1U << 2,
    PaletteSelection = 1U << 4,
    EffectSelection = 1U << 5,
    EffectParameters = 1U << 6,
    OutputTopology = 1U << 7,
    SegmentTopology = 1U << 8,
};

enum class RenderChangeClass : uint8_t
{
    None,
    Trivial,
    Intrusive,
};

using RenderEffectParameterValue = Render::EffectParameterValue;

struct RenderEffectParameterDto
{
    std::string id{};
    RenderEffectParameterValue value = int32_t{0};

    [[nodiscard]] bool operator==(const RenderEffectParameterDto& other) const = default;
};

struct ConfiguredRenderEffectAssignment
{
    std::string requestedEffectId{};
    std::vector<RenderEffectParameterDto> parameterValues{};

    [[nodiscard]] bool operator==(const ConfiguredRenderEffectAssignment& other) const = default;
};

struct AppliedRenderEffectAssignmentState
{
    ConfiguredRenderEffectAssignment configured{};
    std::string resolvedEffectId{};
    std::string resolvedSourceModule{};
    std::string fallbackReason{};
    Render::BaseEffectPtr instance{};
    uint32_t resolvedCatalogVersion = 0;
    bool requestedEffectAvailable = false;
    bool usingFallback = true;
};

struct ConfiguredRenderSegmentState
{
    std::string segmentKey{};
    bool enabled = true;
    std::string paletteId{};
    ConfiguredRenderEffectAssignment effectAssignment{};
    RenderStateChange pendingChangeMask = RenderStateChange::None;
    uint32_t lastChangedStateVersion = 0;
};

struct ConfiguredRenderStateSnapshot
{
    uint32_t stateVersion = 0;
    uint32_t outputGeneration = 0;
    uint32_t mappingGeneration = 0;
    RenderStateChange lastCommittedChangeMask = RenderStateChange::None;
    RenderChangeClass lastCommittedChangeClass = RenderChangeClass::None;
    std::vector<ConfiguredRenderSegmentState> segments{};
};

struct AppliedRenderSegmentState
{
    std::string segmentKey{};
    bool enabled = true;
    std::string selectedPaletteId{};
    uint64_t appliedConfigFingerprint = 0;
    uint64_t appliedEffectSelectionFingerprint = 0;
    uint64_t appliedEffectParametersFingerprint = 0;
    RuntimePaletteHandle palette{};
    AppliedRenderEffectAssignmentState effectAssignment{};
    uint64_t paletteVersion = 0;
    uint32_t renderedFrames = 0;
    uint32_t nextFrameDueAtMs = 0;
    RenderStateChange lastAppliedChangeMask = RenderStateChange::None;
    RenderChangeClass lastAppliedChangeClass = RenderChangeClass::None;
    uint32_t appliedStateVersion = 0;
};

struct AppliedRenderStateSnapshot
{
    uint32_t configuredStateVersion = 0;
    uint32_t appliedStateVersion = 0;
    uint32_t outputGeneration = 0;
    uint32_t mappingGeneration = 0;
    uint32_t renderedFramesTotal = 0;
    RenderStateChange lastAppliedChangeMask = RenderStateChange::None;
    RenderChangeClass lastAppliedChangeClass = RenderChangeClass::None;
    std::vector<AppliedRenderSegmentState> segments{};
};

} // namespace PicoLED