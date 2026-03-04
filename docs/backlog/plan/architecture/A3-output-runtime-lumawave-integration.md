# A3 — Output Runtime (LumaWave Integration)

## Objective

Implement robust output orchestration on top of LumaWave interfaces while preserving explicit separation between addressable strips and non-addressable lights.

## Scope

- Output descriptor parsing/validation.
- Addressable surface mapping and global index resolution.
- Show cycle orchestration with readiness gating.
- Runtime reconfiguration transactions.

## Required Capabilities

1. Descriptor-driven output construction from hardware config.
2. Addressable and non-addressable outputs represented by distinct runtime types.
3. Stable global index resolver for segment writes.
4. `isReadyToUpdate()` aware staged `show()` calls.
5. Aggregated output groups supported as first-class mapping targets.

## Core Interfaces

```cpp
class IOutputSurface
{
public:
    virtual ~IOutputSurface() = default;
    virtual bool isAddressable() const = 0;
    virtual std::span<Color> pixels() = 0;
    virtual bool isReadyToUpdate() const = 0;
    virtual void show() = 0;
    virtual std::string_view key() const = 0;
};

struct BusPixelRef
{
    IOutputSurface* output;
    uint32_t localIndex;
};

class OutputManager
{
public:
    explicit OutputManager(ConfigurationManager& config);
    void begin();
    bool reconfigureFromHardwareConfig();
    std::optional<BusPixelRef> resolvePixel(uint32_t globalIndex);
    void show();
    [[nodiscard]] uint32_t totalAddressablePixels() const;
};
```

## Reconfiguration Transaction

1. Parse and validate candidate descriptor set.
2. Allocate candidate runtime outputs (off-thread or pre-commit phase).
3. Swap active runtime atomically at render-safe boundary.
4. Retire previous runtime after graceful drain.

## Integration Contracts

- A3→A4: render writes call `resolvePixel()` only in render task.
- A3→A2: reconfigure operation exposed as command handler.
- A3→A8: counters for busy outputs, skipped shows, reconfigure failures.

## Performance and Safety Constraints

- No dynamic allocation in render hot path except pre-allocated buffers.
- Aggregated output mapping must be O(1) or amortized O(log n) lookup.
- Busy outputs must not block entire frame indefinitely; apply skip budget.

## Backlog Breakdown

- A3.1 Descriptor schema and parser.
- A3.2 Addressable resolver data structure.
- A3.3 Reconfigure transaction + rollback.
- A3.4 Output telemetry and diagnostic snapshots.
- A3.5 Aggregated output conformance tests.

## Acceptance Criteria

- Resolver correctness proven with cross-bus segment tests.
- Reconfigure preserves system responsiveness and does not corrupt buffers.
- `show()` behavior remains deterministic under mixed ready/busy outputs.
