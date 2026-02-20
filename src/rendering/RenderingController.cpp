#include "rendering/RenderingController.h"

#include <algorithm>

namespace PicoLED
{

// ═══════════════════════════════════════════════════════════════
//  Bus management
// ═══════════════════════════════════════════════════════════════

void RenderingController::configureBuses(std::span<const BusConfig> configs)
{
    // Build the new bus list, reusing unchanged buses.
    std::vector<std::unique_ptr<Bus>> newBuses;
    newBuses.reserve(configs.size());

    for (const auto& cfg : configs)
    {
        // Check if an existing bus with the same key has identical config.
        std::unique_ptr<Bus> reused;
        for (auto& existing : buses_)
        {
            if (existing && existing->key() == cfg.key && existing->config() == cfg)
            {
                reused = std::move(existing);
                break;
            }
        }

        if (reused)
        {
            newBuses.push_back(std::move(reused));
        }
        else
        {
            auto bus = Bus::create(cfg);
            if (bus)
            {
                bus->begin();
            }
            newBuses.push_back(std::move(bus));
        }
    }

    // Destroy any old buses that were not reused.
    for (auto& old : buses_)
    {
        if (old)
        {
            old->cleanup();
        }
    }

    buses_ = std::move(newBuses);
}

void RenderingController::show()
{
    for (auto& bus : buses_)
    {
        if (bus && bus->isValid())
        {
            bus->show();
        }
    }
}

Bus* RenderingController::findBus(const String& key)
{
    for (auto& bus : buses_)
    {
        if (bus && bus->key() == key)
        {
            return bus.get();
        }
    }
    return nullptr;
}

const Bus* RenderingController::findBus(const String& key) const
{
    for (const auto& bus : buses_)
    {
        if (bus && bus->key() == key)
        {
            return bus.get();
        }
    }
    return nullptr;
}

uint8_t RenderingController::busCount() const
{
    return static_cast<uint8_t>(buses_.size());
}

// ═══════════════════════════════════════════════════════════════
//  Segment management
// ═══════════════════════════════════════════════════════════════

std::vector<Segment>& RenderingController::segments()
{
    return segments_;
}

Segment* RenderingController::findSegment(const String& key)
{
    for (auto& seg : segments_)
    {
        if (seg.key() == key)
        {
            return &seg;
        }
    }
    return nullptr;
}

Segment& RenderingController::addSegment(const SegmentConfig& config)
{
    auto resolved = resolveMappings(config.busMappings);

    // Replace if a segment with the same key exists.
    for (auto& seg : segments_)
    {
        if (seg.key() == config.key)
        {
            seg = Segment(config, std::move(resolved));
            return seg;
        }
    }

    segments_.emplace_back(config, std::move(resolved));
    return segments_.back();
}

bool RenderingController::removeSegment(const String& key)
{
    for (auto it = segments_.begin(); it != segments_.end(); ++it)
    {
        if (it->key() == key)
        {
            segments_.erase(it);
            return true;
        }
    }
    return false;
}

// ═══════════════════════════════════════════════════════════════
//  Mapping computation
// ═══════════════════════════════════════════════════════════════

std::vector<BusMapping> RenderingController::resolveMappings(
    const std::vector<BusMappingConfig>& mappingConfigs) const
{
    std::vector<BusMapping> resolved;
    resolved.reserve(mappingConfigs.size());

    for (const auto& mc : mappingConfigs)
    {
        // Look up the bus by key.
        Bus* bus = nullptr;
        for (const auto& b : buses_)
        {
            if (b && b->key() == mc.busKey)
            {
                bus = b.get();
                break;
            }
        }

        if (!bus)
        {
            continue;  // Skip unresolved mappings.
        }

        BusMapping mapping;
        mapping.bus               = bus;
        mapping.busLocalStart     = mc.busLocalStart;
        mapping.segmentLocalStart = mc.segmentLocalStart;
        mapping.length            = mc.length;
        resolved.push_back(mapping);
    }

    return resolved;
}

} // namespace PicoLED
