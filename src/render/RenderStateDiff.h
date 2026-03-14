#pragma once

#include <cstdint>

#include "render/RenderStateTypes.h"

namespace PicoLED
{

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

inline constexpr RenderChangeClass classifyRenderStateChange(const RenderStateChange changeMask)
{
    constexpr RenderStateChange IntrusiveChanges = RenderStateChange::SegmentAdded | RenderStateChange::SegmentRemoved |
                                                   RenderStateChange::OutputTopology |
                                                   RenderStateChange::SegmentTopology;

    constexpr RenderStateChange TrivialChanges =
        RenderStateChange::RenderMode | RenderStateChange::PaletteSelection | RenderStateChange::EffectSelection |
        RenderStateChange::EffectParameters | RenderStateChange::OverlaySelection |
        RenderStateChange::OverlayParameters;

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

inline RenderStateChange determineConfiguredSegmentChange(const ConfiguredRenderSegmentState& current,
                                                          const ConfiguredRenderSegmentState& updated)
{
    RenderStateChange changeMask = RenderStateChange::None;

    if (current.renderMode != updated.renderMode)
    {
        changeMask |= RenderStateChange::RenderMode;
    }

    if (current.paletteSource.kind != updated.paletteSource.kind ||
        current.paletteSource.stops != updated.paletteSource.stops ||
        current.paletteSource.generatorId != updated.paletteSource.generatorId ||
        current.paletteSource.params != updated.paletteSource.params)
    {
        changeMask |= RenderStateChange::PaletteSelection;
    }

    if (current.effectAssignment.requestedEffectId != updated.effectAssignment.requestedEffectId)
    {
        changeMask |= RenderStateChange::EffectSelection;
    }

    if (current.effectAssignment.parameterValues != updated.effectAssignment.parameterValues)
    {
        changeMask |= RenderStateChange::EffectParameters;
    }

    if (current.overlayAssignment.requestedEffectId != updated.overlayAssignment.requestedEffectId)
    {
        changeMask |= RenderStateChange::OverlaySelection;
    }

    if (current.overlayAssignment.parameterValues != updated.overlayAssignment.parameterValues)
    {
        changeMask |= RenderStateChange::OverlayParameters;
    }

    return changeMask;
}

} // namespace PicoLED