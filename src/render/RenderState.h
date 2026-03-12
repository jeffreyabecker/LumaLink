#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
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
    OutputBinding = 1U << 3,
    PaletteSelection = 1U << 4,
    EffectSelection = 1U << 5,
    EffectParameters = 1U << 6,
    OutputTopology = 1U << 7,
    SegmentTopology = 1U << 8,
};

inline constexpr RenderStateChange operator|(const RenderStateChange lhs, const RenderStateChange rhs)
{
    return static_cast<RenderStateChange>(static_cast<uint32_t>(lhs) | static_cast<uint32_t>(rhs));
}

inline constexpr RenderStateChange operator&(const RenderStateChange lhs, const RenderStateChange rhs)
{
    return static_cast<RenderStateChange>(static_cast<uint32_t>(lhs) & static_cast<uint32_t>(rhs));
}

inline RenderStateChange& operator|=(RenderStateChange& lhs, const RenderStateChange rhs)
{
    lhs = lhs | rhs;
    return lhs;
}

inline constexpr bool hasAnyRenderStateChange(const RenderStateChange value, const RenderStateChange mask)
{
    return static_cast<uint32_t>(value & mask) != 0U;
}

enum class RenderChangeClass : uint8_t
{
    None,
    Trivial,
    Intrusive,
};

inline constexpr RenderChangeClass classifyRenderStateChange(const RenderStateChange changeMask)
{
    constexpr RenderStateChange IntrusiveChanges =
        RenderStateChange::SegmentAdded | RenderStateChange::SegmentRemoved | RenderStateChange::OutputBinding |
        RenderStateChange::OutputTopology | RenderStateChange::SegmentTopology;

    constexpr RenderStateChange TrivialChanges = RenderStateChange::Enabled | RenderStateChange::PaletteSelection |
                                                 RenderStateChange::EffectSelection |
                                                 RenderStateChange::EffectParameters;

    if (hasAnyRenderStateChange(changeMask, IntrusiveChanges))
    {
        return RenderChangeClass::Intrusive;
    }

    if (hasAnyRenderStateChange(changeMask, TrivialChanges))
    {
        return RenderChangeClass::Trivial;
    }

    return RenderChangeClass::None;
}

using RenderEffectParameterValue = Render::EffectParameterValue;

struct RenderEffectParameterDto
{
    std::string id{};
    RenderEffectParameterValue value = int32_t{0};

    [[nodiscard]] bool operator==(const RenderEffectParameterDto& other) const = default;
};

struct ConfiguredRenderSegmentState
{
    std::string segmentKey{};
    bool enabled = true;
    std::string outputBindingKey{};
    std::string paletteId{};
    std::string effectId{};
    std::vector<RenderEffectParameterDto> effectParameters{};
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

class IConfiguredRenderStateSource
{
  public:
    virtual ~IConfiguredRenderStateSource() = default;

    [[nodiscard]] virtual ConfiguredRenderStateSnapshot snapshot() const = 0;
};

class IRenderEffectResolver
{
  public:
    virtual ~IRenderEffectResolver() = default;

    [[nodiscard]] virtual Render::BaseEffectPtr createEffect(std::string_view effectId) const = 0;
};

struct AppliedRenderSegmentState
{
    std::string segmentKey{};
    bool enabled = true;
    std::string outputBindingKey{};
    std::string paletteId{};
    std::string effectId{};
    std::vector<RenderEffectParameterDto> effectParameters{};
    RuntimePaletteHandle palette{};
    Render::BaseEffectPtr effect{};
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
    RenderStateChange lastAppliedChangeMask = RenderStateChange::None;
    RenderChangeClass lastAppliedChangeClass = RenderChangeClass::None;
    std::vector<AppliedRenderSegmentState> segments{};
};

class ConfiguredRenderStateStore : public IConfiguredRenderStateSource
{
  public:
    [[nodiscard]] ConfiguredRenderStateSnapshot snapshot() const override { return snapshot_; }

    [[nodiscard]] bool upsertSegment(ConfiguredRenderSegmentState segment)
    {
        if (segment.segmentKey.empty())
        {
            return false;
        }

        if (segment.outputBindingKey.empty())
        {
            segment.outputBindingKey = segment.segmentKey;
        }

        ConfiguredRenderSegmentState* existing = findSegmentMutable(segment.segmentKey);
        if (existing == nullptr)
        {
            const uint32_t nextVersion = snapshot_.stateVersion + 1U;
            segment.pendingChangeMask = RenderStateChange::SegmentAdded;
            segment.lastChangedStateVersion = nextVersion;
            snapshot_.segments.push_back(std::move(segment));
            commitMutation(RenderStateChange::SegmentAdded);
            return true;
        }

        const RenderStateChange changeMask = determineSegmentChange(*existing, segment);
        if (changeMask == RenderStateChange::None)
        {
            return false;
        }

        existing->enabled = segment.enabled;
        existing->outputBindingKey = std::move(segment.outputBindingKey);
        existing->paletteId = std::move(segment.paletteId);
        existing->effectId = std::move(segment.effectId);
        existing->effectParameters = std::move(segment.effectParameters);

        const uint32_t nextVersion = snapshot_.stateVersion + 1U;
        existing->pendingChangeMask = changeMask;
        existing->lastChangedStateVersion = nextVersion;
        commitMutation(changeMask);
        return true;
    }

    [[nodiscard]] bool removeSegment(std::string_view segmentKey)
    {
        const auto iterator = std::find_if(snapshot_.segments.begin(), snapshot_.segments.end(),
                                           [segmentKey](const ConfiguredRenderSegmentState& segment)
                                           { return segment.segmentKey == segmentKey; });

        if (iterator == snapshot_.segments.end())
        {
            return false;
        }

        snapshot_.segments.erase(iterator);
        commitMutation(RenderStateChange::SegmentRemoved);
        return true;
    }

    [[nodiscard]] bool clear()
    {
        if (snapshot_.segments.empty())
        {
            return false;
        }

        snapshot_.segments.clear();
        commitMutation(RenderStateChange::SegmentRemoved);
        return true;
    }

    [[nodiscard]] bool setSegmentEnabled(std::string_view segmentKey, const bool enabled)
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.enabled = enabled;
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentPalette(std::string_view segmentKey, std::string paletteId)
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.paletteId = std::move(paletteId);
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setSegmentEffect(std::string_view segmentKey, std::string effectId,
                                        std::vector<RenderEffectParameterDto> effectParameters = {})
    {
        ConfiguredRenderSegmentState* segment = findSegmentMutable(segmentKey);
        if (segment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *segment;
        updated.effectId = std::move(effectId);
        updated.effectParameters = std::move(effectParameters);
        return upsertSegment(std::move(updated));
    }

    [[nodiscard]] bool setTopologyGenerations(const uint32_t outputGeneration, const uint32_t mappingGeneration)
    {
        RenderStateChange changeMask = RenderStateChange::None;

        if (snapshot_.outputGeneration != outputGeneration)
        {
            snapshot_.outputGeneration = outputGeneration;
            changeMask |= RenderStateChange::OutputTopology;
        }

        if (snapshot_.mappingGeneration != mappingGeneration)
        {
            snapshot_.mappingGeneration = mappingGeneration;
            changeMask |= RenderStateChange::SegmentTopology;
        }

        if (changeMask == RenderStateChange::None)
        {
            return false;
        }

        commitMutation(changeMask);
        return true;
    }

  private:
    [[nodiscard]] ConfiguredRenderSegmentState* findSegmentMutable(std::string_view segmentKey)
    {
        const auto iterator = std::find_if(snapshot_.segments.begin(), snapshot_.segments.end(),
                                           [segmentKey](const ConfiguredRenderSegmentState& segment)
                                           { return segment.segmentKey == segmentKey; });

        if (iterator == snapshot_.segments.end())
        {
            return nullptr;
        }

        return &(*iterator);
    }

    [[nodiscard]] static RenderStateChange determineSegmentChange(const ConfiguredRenderSegmentState& current,
                                                                  const ConfiguredRenderSegmentState& updated)
    {
        RenderStateChange changeMask = RenderStateChange::None;

        if (current.enabled != updated.enabled)
        {
            changeMask |= RenderStateChange::Enabled;
        }

        if (current.outputBindingKey != updated.outputBindingKey)
        {
            changeMask |= RenderStateChange::OutputBinding;
        }

        if (current.paletteId != updated.paletteId)
        {
            changeMask |= RenderStateChange::PaletteSelection;
        }

        if (current.effectId != updated.effectId)
        {
            changeMask |= RenderStateChange::EffectSelection;
        }

        if (current.effectParameters != updated.effectParameters)
        {
            changeMask |= RenderStateChange::EffectParameters;
        }

        return changeMask;
    }

    void commitMutation(const RenderStateChange changeMask)
    {
        snapshot_.stateVersion += 1U;
        snapshot_.lastCommittedChangeMask = changeMask;
        snapshot_.lastCommittedChangeClass = classifyRenderStateChange(changeMask);
    }

    ConfiguredRenderStateSnapshot snapshot_{};
};

} // namespace PicoLED