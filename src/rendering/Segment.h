#pragma once

#include <Arduino.h>
#include <span>
#include <stdint.h>
#include <vector>
#include <ranges>

#include "rendering/BusMapping.h"
#include "rendering/Color.h"
#include "rendering/Palette.h"

namespace PicoLED
{

/// Serialisable specification for a Segment.
/// Captures all user-visible settings without runtime state (bus mappings).
struct SegmentConfig
{
    // ─── Identity ──────────────────────────────────
    String key;

    // ─── Visual configuration ──────────────────────────
    Palette palette{};

    // ─── Geometry options ──────────────────────────────
    bool on          = true;
    bool reverse     = false;
    bool mirror      = false;

    // ─── Bus mappings (serialisable) ───────────────────
    std::vector<BusMappingConfig> busMappings;
};

/// A Segment is a live pixel surface built each render frame.
///
/// Segments are constructed by RenderingController from a SegmentConfig
/// and a pre-resolved vector of BusMappings.  They are rebuilt every
/// render loop so that bus pointer validity is always guaranteed.
///
/// Pixel access is routed through the BusMapping entries — one per bus
/// the segment overlaps.
///
/// Thread safety: the render task is the sole accessor of segments
/// during normal operation.  No mutex/semaphore is needed.
class Segment
{
public:
    // ─── Construction ──────────────────────────────────

    /// Construct from a SegmentConfig and pre-resolved bus mappings.
    Segment(const SegmentConfig& config, std::vector<BusMapping> resolvedMappings);

    // ─── Configuration access ────────────────────────

    /// The full segment configuration.
    [[nodiscard]] const SegmentConfig& config() const { return config_; }
    [[nodiscard]] SegmentConfig& config() { return config_; }
    /// The segment's palette (convenience access).
    [[nodiscard]] Palette& palette() { return config_.palette; }
    [[nodiscard]] const Palette& palette() const { return config_.palette; }

    /// Convenience: the unique string key.
    [[nodiscard]] const String& key() const { return config_.key; }

    // ─── Bus mappings ──────────────────────────────────


    // ─── Pixel access ──────────────────────────────────

    /// Write a contiguous run of pixels starting at startIndex.
    /// Accepts any range whose value_type is Color (span, vector, array, etc.).
    /// Applies reverse and mirror transforms, then writes the result to
    /// the appropriate bus(es) via the mappings.
    template <std::ranges::input_range R>
        requires std::same_as<std::ranges::range_value_t<R>, Color>
    void setPixelColors(uint16_t startIndex, R&& colors)
    {
        if (!config_.on)
        {
            return;
        }

        uint16_t ci = 0;
        for (const Color& color : colors)
        {
            const uint16_t idx = static_cast<uint16_t>(startIndex + ci);
            if (idx >= length_)
            {
                break;
            }

            const uint16_t physLocal = config_.reverse
                ? static_cast<uint16_t>(length_ - 1 - idx)
                : idx;

            writePhysical(physLocal, color);

            if (config_.mirror)
            {
                writePhysical(static_cast<uint16_t>(physicalLength_ - 1 - physLocal), color);
            }

            ++ci;
        }
    }

    /// Read a contiguous run of virtual pixels starting at startIndex
    /// into the provided span.  Applies reverse transform.
    void getPixelColors(uint16_t startIndex, std::span<Color> out) const;

    /// Number of addressable pixels.
    /// When mirrored, this is half the physical length (rounded up for
    /// odd counts — the centre pixel mirrors onto itself).
    [[nodiscard]] uint16_t length() const;

private:
    /// Write a color at a segment-local physical index using the bus mappings.
    void writePhysical(uint16_t segLocalIndex, Color color);

    /// Read a color at a segment-local physical index using the bus mappings.
    [[nodiscard]] Color readPhysical(uint16_t segLocalIndex) const;

    std::vector<BusMapping> resolvedMappings_;
    SegmentConfig config_;
    // physicalLength_ is the total pixel count across all mapped buses; length_ is the virtual segment length after mirror transformation.
    uint16_t physicalLength_ = 0;
    uint16_t length_ = 0;
};

} // namespace PicoLED
