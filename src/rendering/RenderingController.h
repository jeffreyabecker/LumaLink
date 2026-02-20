#pragma once

#include <memory>
#include <span>
#include <stdint.h>
#include <vector>

#include "rendering/Bus.h"
#include "rendering/BusConfig.h"
#include "rendering/BusMapping.h"
#include "rendering/Color.h"
#include "rendering/Segment.h"

namespace PicoLED
{

/// Central runtime state owner for the rendering system.
///
/// Holds the live Bus instances and the Segment list, making it the
/// single authoritative source for what hardware exists and what is
/// being rendered onto it.
///
/// This is NOT a *Manager — it does not own configuration state.
/// It receives BusConfig values from the configuration layer and
/// manages the hardware lifetime that results.
///
/// Thread safety for segments: the render task is the sole accessor
/// during normal operation.  No mutex/semaphore is used.
class RenderingController
{
public:
    RenderingController() = default;

    // Non-copyable, non-movable (buses hold references into us).
    RenderingController(const RenderingController&) = delete;
    RenderingController& operator=(const RenderingController&) = delete;

    // ═══════════════════════════════════════════════════
    //  Bus management
    // ═══════════════════════════════════════════════════

    /// Reconcile running buses against a new config list.
    ///
    /// Buses whose BusConfig is unchanged are kept as-is.
    /// Buses whose config has changed are torn down and recreated.
    /// Buses not present in the new list are destroyed.
    /// New entries are constructed and begin()-ed.
    void configureBuses(std::span<const BusConfig> configs);

    /// Push pixel data to all buses.
    void show();

    /// Find a bus by key.  Returns nullptr if not found.
    [[nodiscard]] Bus* findBus(const String& key);
    [[nodiscard]] const Bus* findBus(const String& key) const;

    /// Number of active buses.
    [[nodiscard]] uint8_t busCount() const;

    // ═══════════════════════════════════════════════════
    //  Segment management
    // ═══════════════════════════════════════════════════

    /// Access segments.
    [[nodiscard]] std::vector<Segment>& segments();

    /// Find a segment by key.  Returns nullptr if not found.
    [[nodiscard]] Segment* findSegment(const String& key);

    /// Add or replace a segment.  Resolves bus mappings from configs
    /// and emplaces the Segment immediately.  If a segment with the
    /// same key exists it is replaced.
    Segment& addSegment(const SegmentConfig& config);

    /// Remove a segment by key.  Returns true if found and removed.
    bool removeSegment(const String& key);

private:
    /// Resolve BusMappingConfigs to live BusMappings (key → pointer).
    [[nodiscard]] std::vector<BusMapping> resolveMappings(
        const std::vector<BusMappingConfig>& mappingConfigs) const;

    std::vector<std::unique_ptr<Bus>> buses_;
    std::vector<Segment> segments_;
};

} // namespace PicoLED
