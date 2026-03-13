#pragma once

#include <bit>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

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

    constexpr RenderStateChange TrivialChanges = RenderStateChange::RenderMode | RenderStateChange::PaletteSelection |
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

    return changeMask;
}

inline constexpr uint64_t RenderStateFingerprintOffsetBasis = 14695981039346656037ull;
inline constexpr uint64_t RenderStateFingerprintPrime = 1099511628211ull;

inline void appendRenderStateFingerprintByte(uint64_t& fingerprint, const uint8_t value)
{
    fingerprint ^= value;
    fingerprint *= RenderStateFingerprintPrime;
}

inline void appendRenderStateFingerprintBool(uint64_t& fingerprint, const bool value)
{
    appendRenderStateFingerprintByte(fingerprint, value ? 1U : 0U);
}

inline void appendRenderStateFingerprintU32(uint64_t& fingerprint, const uint32_t value)
{
    for (uint32_t shift = 0; shift < 32; shift += 8)
    {
        appendRenderStateFingerprintByte(fingerprint, static_cast<uint8_t>((value >> shift) & 0xFFu));
    }
}

inline void appendRenderStateFingerprintU64(uint64_t& fingerprint, const uint64_t value)
{
    for (uint32_t shift = 0; shift < 64; shift += 8)
    {
        appendRenderStateFingerprintByte(fingerprint, static_cast<uint8_t>((value >> shift) & 0xFFu));
    }
}

inline void appendRenderStateFingerprintString(uint64_t& fingerprint, const std::string_view value)
{
    appendRenderStateFingerprintU64(fingerprint, static_cast<uint64_t>(value.size()));
    for (const char character : value)
    {
        appendRenderStateFingerprintByte(fingerprint, static_cast<uint8_t>(character));
    }
}

inline uint64_t fingerprintRenderEffectParameterValue(const Render::EffectParameterValue& value)
{
    uint64_t fingerprint = RenderStateFingerprintOffsetBasis;
    std::visit(
        [&fingerprint](const auto& concreteValue)
        {
            using TValue = std::decay_t<decltype(concreteValue)>;

            if constexpr (std::is_same_v<TValue, int32_t>)
            {
                appendRenderStateFingerprintByte(fingerprint, 1U);
                appendRenderStateFingerprintU32(fingerprint, static_cast<uint32_t>(concreteValue));
            }
            else if constexpr (std::is_same_v<TValue, float>)
            {
                appendRenderStateFingerprintByte(fingerprint, 2U);
                appendRenderStateFingerprintU32(fingerprint, std::bit_cast<uint32_t>(concreteValue));
            }
            else if constexpr (std::is_same_v<TValue, bool>)
            {
                appendRenderStateFingerprintByte(fingerprint, 3U);
                appendRenderStateFingerprintBool(fingerprint, concreteValue);
            }
            else if constexpr (std::is_same_v<TValue, std::string>)
            {
                appendRenderStateFingerprintByte(fingerprint, 4U);
                appendRenderStateFingerprintString(fingerprint, concreteValue);
            }
        },
        value);
    return fingerprint;
}

inline uint64_t fingerprintRenderEffectParameters(const std::span<const RenderEffectParameterDto> parameters)
{
    uint64_t fingerprint = RenderStateFingerprintOffsetBasis;
    appendRenderStateFingerprintU64(fingerprint, static_cast<uint64_t>(parameters.size()));
    for (const RenderEffectParameterDto& parameter : parameters)
    {
        appendRenderStateFingerprintString(fingerprint, parameter.id);
        appendRenderStateFingerprintU64(fingerprint, fingerprintRenderEffectParameterValue(parameter.value));
    }

    return fingerprint;
}

inline uint64_t fingerprintRenderEffectSelection(const std::string_view effectId)
{
    uint64_t fingerprint = RenderStateFingerprintOffsetBasis;
    appendRenderStateFingerprintString(fingerprint, effectId);
    return fingerprint;
}

inline uint64_t fingerprintConfiguredRenderSegment(const ConfiguredRenderSegmentState& configuredSegment)
{
    uint64_t fingerprint = RenderStateFingerprintOffsetBasis;
    appendRenderStateFingerprintString(fingerprint, configuredSegment.segmentKey);
    appendRenderStateFingerprintString(fingerprint, toString(configuredSegment.renderMode));
    appendRenderStateFingerprintByte(fingerprint, static_cast<uint8_t>(configuredSegment.paletteSource.kind));
    appendRenderStateFingerprintString(fingerprint, configuredSegment.paletteSource.stops);
    appendRenderStateFingerprintString(fingerprint, configuredSegment.paletteSource.generatorId);
    appendRenderStateFingerprintU64(fingerprint, static_cast<uint64_t>(configuredSegment.paletteSource.params.size()));
    for (const auto& [key, value] : configuredSegment.paletteSource.params)
    {
        appendRenderStateFingerprintString(fingerprint, key);
        appendRenderStateFingerprintString(fingerprint, value);
    }
    appendRenderStateFingerprintString(fingerprint, configuredSegment.effectAssignment.requestedEffectId);
    appendRenderStateFingerprintU64(
        fingerprint, fingerprintRenderEffectParameters(configuredSegment.effectAssignment.parameterValues));
    return fingerprint;
}

} // namespace PicoLED