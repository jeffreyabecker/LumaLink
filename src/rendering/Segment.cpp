#include "rendering/Segment.h"

#include "rendering/Bus.h"

namespace PicoLED
{

// ─── Construction ──────────────────────────────────────────────

Segment::Segment(const SegmentConfig& config, std::vector<BusMapping> resolvedMappings)
    : config_(config)
    , resolvedMappings_(std::move(resolvedMappings))
{
    physicalLength_ = 0;
    for (const auto& m : resolvedMappings_)
    {
        physicalLength_ += m.length;
    }

    length_ = config_.mirror
        ? static_cast<uint16_t>((physicalLength_ + 1) / 2)
        : physicalLength_;
}

// ─── Pixel access ──────────────────────────────────────────────

void Segment::getPixelColors(uint16_t startIndex, std::span<Color> out) const
{
    for (uint16_t ci = 0; ci < out.size(); ++ci)
    {
        const uint16_t idx = static_cast<uint16_t>(startIndex + ci);
        if (!config_.on || idx >= length_)
        {
            out[ci] = Color::black();
            continue;
        }

        const uint16_t physLocal = config_.reverse
            ? static_cast<uint16_t>(length_ - 1 - idx)
            : idx;

        out[ci] = readPhysical(physLocal);
    }
}


// ─── Geometry ──────────────────────────────────────────────────

uint16_t Segment::length() const
{
    return length_;
}

// ─── Physical pixel access via bus mappings ────────────────────

void Segment::writePhysical(uint16_t segLocalIndex, Color color)
{
    for (const auto& mapping : resolvedMappings_)
    {
        if (segLocalIndex >= mapping.segmentLocalStart &&
            segLocalIndex < mapping.segmentLocalStart + mapping.length)
        {
            const uint16_t busIndex = static_cast<uint16_t>(
                mapping.busLocalStart + (segLocalIndex - mapping.segmentLocalStart));
            mapping.bus->setPixelColor(busIndex, color);
            return;
        }
    }
}

Color Segment::readPhysical(uint16_t segLocalIndex) const
{
    for (const auto& mapping : resolvedMappings_)
    {
        if (segLocalIndex >= mapping.segmentLocalStart &&
            segLocalIndex < mapping.segmentLocalStart + mapping.length)
        {
            const uint16_t busIndex = static_cast<uint16_t>(
                mapping.busLocalStart + (segLocalIndex - mapping.segmentLocalStart));
            return mapping.bus->getPixelColor(busIndex);
        }
    }

    return Color::black();
}

} // namespace PicoLED
