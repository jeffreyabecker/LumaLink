# A3 — Output Runtime (LumaWave Integration)

## Objective

Implement robust output orchestration directly on top of LumaWave strip/light primitives (`IPixelBus` where applicable) while preserving explicit `Strip` vs `Light` intent in configuration and diagnostics, including module-provided output construction for custom protocols/transports.

Include policy:

- PicoLED public headers for this architecture should avoid exposing LumaWave types when practical.
- Output implementation files may include the narrow LumaWave headers required for the buses, protocols, and transports they instantiate.

## Scope

- Output descriptor parsing/validation.
- Addressable surface mapping and precomputed view/window resolution.
- Show cycle orchestration with readiness gating.
- Runtime reconfiguration transactions.
- Module-contributed `IPixelBus` builders for custom protocol/transport stacks.

## Required Capabilities

1. Descriptor-driven output construction from hardware config.
2. `Strip` and `Light` outputs represented by distinct descriptor classes, but consumable through one runtime output seam.
3. Stable precomputed mapping views for segment writes.
4. `isReadyToUpdate()` aware staged `show()` calls.
5. Aggregated output groups supported as first-class mapping targets via LumaWave aggregate/composite strip groups.
6. Segment/window mapping supported via `PixelView` chunk/slice semantics.
7. Topology consumed directly by runtime mapping services, not via `PixelView` 2D helpers.
8. Modules may register output builder providers that construct `IPixelBus` from descriptor-driven protocol/transport settings.
9. Builder provider add/remove is applied atomically at safe reconfigure boundaries.
10. Output runtime application (`show`, output swap, mapping-view visibility) executes on Core 1 render context; Core 0 interacts via command/reconfigure handoff.

## Core Interfaces

```cpp
template <typename TColor>
class IPixelBus
{
public:
    virtual ~IPixelBus() = default;
    virtual void begin() = 0;
    virtual void show() = 0;
    virtual bool isReadyToUpdate() const = 0;
    virtual PixelView<TColor>& pixels() = 0;
    virtual const PixelView<TColor>& pixels() const = 0;
};

class OutputManager
{
public:
    explicit OutputManager(ConfigurationManager& config);
    void begin();
    bool reconfigureFromHardwareConfig();
    std::optional<lw::PixelView<Color>> pixelsForRange(uint32_t globalStart,
                                                       uint32_t length);
    void show();
    [[nodiscard]] uint32_t totalAddressablePixels() const;
};

struct OutputBuildContext
{
    ConfigurationManager& configuration;
    std::string_view outputKey;
    std::string_view protocol;
    std::string_view transport;
};

class IBusBuilderProvider
{
public:
    virtual ~IBusBuilderProvider() = default;
    virtual std::string_view id() const = 0;
    virtual bool canBuild(const OutputDescriptor& descriptor) const = 0;
    virtual std::unique_ptr<lw::IPixelBus<Color>> build(const OutputDescriptor& descriptor,
                                                         const OutputBuildContext& context) = 0;
};
```

Recommended runtime model expansion:

```cpp
enum class OutputKind : uint8_t
{
    Strip,
    Light,
    AggregateStrip,
};

struct OutputDescriptor
{
    std::string key;
    OutputKind kind;
    bool enabled = true;
    uint32_t length = 0;                   // addressable only
    std::string protocol;
    std::string transport;
    std::optional<std::string> driver;     // light only
    std::vector<std::string> members;      // aggregateStrip only
    std::optional<std::string> topology;   // aggregateStrip only
    std::optional<std::string> builderProviderId;  // explicit module provider selection when required
    std::optional<std::string> shader;
};

struct OutputRuntime
{
    OutputDescriptor descriptor;
    lw::IPixelBus<Color>* output = nullptr;    // non-owning runtime seam pointer for strip outputs
    uint32_t globalStart = 0;                  // addressable only
    uint32_t globalStop = 0;                   // addressable only
};
```

`pixels()` contract:

- Returns a LumaWave `PixelView` over one or more pixel chunks.
- The view is non-owning with respect to pixel storage; chunk composition may be contiguous or segmented.
- Callers must not cache pointers/references across runtime reconfiguration swaps.
- Writes through this accessor are render-task-only.

## Coverage Check (Requested)

### 1) Output surfaces that are sub-segments of `IPixelBus`es

Covered with LumaWave-native windows over `PixelView`.

Note: current LumaWave exports segment behavior through view slicing/windowing; it does not require a distinct `SegmentBus` seam to model segment outputs in PicoLED.

- A logical strip may target `baseOffset + length` within an output's `pixels()` view.
- Segment views should be implemented using `PixelView::slice(start, end)` and/or chunk-level offsets.
- OutputManager should precompute the relevant windows/chunks so the render path can ask for a range view rather than resolving individual pixels.

### 2) Output surfaces that span multiple `IPixelBus`es

Covered by `AggregateBus` and `CompositeBus`.

- `AggregateBus<TColor>` supports non-owning aggregation via `span<IPixelBus<TColor>*>`.
- `CompositeBus<TBuses...>` supports owning aggregation of typed child buses.
- Both expose merged `PixelView` chunks, and both fan out `begin()`, `show()`, and readiness checks deterministically.

### 3) Output surfaces in multiple dimensions

Covered via direct topology consumption (not `PixelView` 2D helpers).

- `PixelView` is treated as a linear/chunked pixel container only.
- Coordinate mapping (`x,y -> linear index`) must be provided by topology data/services directly.
- A3 resolver consumes topology metadata as an input when building mapping tables.

## Suggested Mapping Extensions

```cpp
struct SurfaceSlice
{
    uint32_t baseOffset;   // offset into underlying output buffer
    uint32_t length;
};

struct SurfaceMember
{
    lw::IPixelBus<Color>* output;
    SurfaceSlice slice;
};

struct SurfaceChunk
{
    lw::PixelView<Color>::ChunkType pixels;
    uint32_t logicalBase;
};

class OutputPixelView
{
public:
    explicit OutputPixelView(std::span<SurfaceChunk> chunks);

    [[nodiscard]] uint32_t size() const;
    Color operator[](uint32_t index) const;
    ColorRef operator[](uint32_t index);

    auto begin();
    auto end();
    auto begin() const;
    auto end() const;
};
```

Naming decision: use LumaWave `PixelView` as the canonical view type. If a PicoLED-specific adapter remains needed for resolver metadata, name it `OutputPixelView` to avoid API ambiguity.

Iterator/view decision:

- LumaWave `PixelView` already provides `begin()/end()`, `chunks()`, `concatenate(...)`, and `slice(start, end)`.
- A3 should consume those directly rather than re-implementing iterator or chunk traversal types.
- No 2D coordinate API should be added to PicoLED `PixelView` adapters.

## Descriptor and Validation Rules

- Every output must have a unique `key`.
- `Strip` outputs require `length > 0` and valid protocol/transport pair.
- `Light` outputs represent a single logical endpoint and must not gain strip semantics merely because their implementation uses `LightBus` or a one-pixel `IPixelBus`.
- Direct `Light` control is exposed through light-channel APIs, not through segment pixel mapping.
- `AggregateStrip` outputs require at least one referenced member and expose strip semantics only at the aggregate surface.
- Multiple `Light` members may participate in an explicit aggregate strip descriptor, but each member remains logically a `Light`.
- Protocol/transport resolution order:
    - explicit `builderProviderId` (if provided),
    - built-in providers,
    - module providers in deterministic registration order.
- If no provider can build a descriptor, validation fails with stable code `OUTPUT_BUILDER_NOT_FOUND`.
- If multiple providers claim same descriptor without explicit `builderProviderId`, validation fails with `OUTPUT_BUILDER_AMBIGUOUS`.
- Aggregated addressable descriptors must validate member references and total effective length.
- Invalid descriptors fail pre-commit with stable code `OUTPUT_DESCRIPTOR_INVALID`.

## Address Mapping Contract

- `pixelsForRange(globalStart, length)` must be deterministic and side-effect free.
- Mapping semantics:
    - If no addressable output coverage exists for the requested range -> return `nullopt`.
    - If the covered output is disabled -> return `nullopt` and increment `mapping_disabled_count`.
    - Otherwise return a LumaWave `PixelView` spanning one or more precomputed chunks/windows.
- Preferred implementation:
    - contiguous interval or chunk table built at configure/reconfigure time,
    - render-time resolution that reuses `PixelView::slice(...)` and aggregate/composite chunk composition,
    - no PicoLED hot-path per-pixel lookup when a cached range mapping is sufficient.

## Show Cycle Semantics (Normative)

For each render frame:

1. Collect addressable outputs eligible for show.
2. Evaluate readiness via `isReadyToUpdate()`.
3. Apply skip policy for busy outputs (bounded skip budget).
4. Call `show()` only for eligible outputs.
5. Emit telemetry counters and timing metrics.

Busy output handling:

- Must not block whole frame loop.
- If output exceeds skip budget threshold, emit warning diagnostic event.

Core-affinity note:

- Show scheduling and `IPixelBus::show()` calls run on Core 1 only.
- Core 0 never calls `show()` directly; it issues command/reconfigure intents through A2.

## Reconfiguration State Machine

States:

- `Idle`
- `Validating`
- `BuildingCandidate`
- `Swapping`
- `DrainingOld`
- `FailedRollback`

Rules:

- Only one reconfiguration transaction in flight.
- Render task observes either old runtime or new runtime, never partial blend.
- On swap failure, revert to previous runtime and emit `OUTPUT_RECONFIG_ROLLBACK`.

Cross-core reconfigure contract:

- Descriptor parse/validation and candidate planning may occur on Core 0.
- Runtime swap point is executed on Core 1 at render-safe boundary.
- Command acknowledgement semantics follow A2 policy (`commit` vs optional `sync-to-render-apply`).

## Telemetry and Diagnostics Contract

Minimum counters:

- `outputs_total`
- `outputs_addressable_total`
- `show_calls_total`
- `show_skipped_busy_total`
- `mapping_miss_total`
- `reconfigure_success_total`
- `reconfigure_failure_total`
- `surface_span_members_total`         // logical strips spanning multiple output members
- `surface_subsegment_total`           // strip windows into larger output buffers
- `output_reconfigure_queue_depth_max`
- `output_reconfigure_apply_lag_frames`

Minimum timing metrics:

- `show_latency_us_p50/p95`
- `reconfigure_duration_ms`
- `reconfigure_apply_lag_ms`            // Core 0 commit to Core 1 applied swap

## Reconfiguration Transaction

1. Parse and validate candidate descriptor set.
2. Snapshot active builder-provider catalog (built-in + module) for transaction consistency.
3. Allocate candidate runtime outputs (off-thread or pre-commit phase).
4. Swap active runtime atomically at render-safe boundary.
5. Retire previous runtime after graceful drain.

## Integration Contracts

- A3→A4: render writes obtain `PixelView` windows/chunks only in render task.
- A3→A2: reconfigure operation exposed as command handler.
- A3→A8: counters for busy outputs, skipped shows, reconfigure failures.

Additional integration constraints:

- A3→A1: reconfiguration is blocked during non-running kernel phases unless explicitly allowed.
- A3→A5: adapter-triggered reconfigure commands must return transaction result and resulting state version.
- A3→A7: module lifecycle hooks register/revoke `IOutputBuilderProvider` implementations for custom protocol/transport support.
- A3→A2: expose output-runtime applied version so adapters can report `renderAppliedStateVersion` where supported.

Buffering integration note (LumaWave):

- Runtime output access should prefer `IPixelBus::pixels()` directly.
- Reconfiguration swaps must invalidate prior output pointers/views by generation change.
- Any staged copy/back-buffer strategy must preserve `PixelView` chunk/reference validity for the active frame only.
- `show()` scheduling remains gated by `isReadyToUpdate()` at the output primitive level.

## Strip/Light-First Runtime Decision

Decision: consume raw `lw::IPixelBus<Color>` in the runtime core, not a parallel PicoLED output-surface virtual hierarchy.

Rationale:

- `IPixelBus` now exposes the full runtime seam needed by A3 (`begin`, `show`, `isReadyToUpdate`, `pixels`).
- `PixelView` moved into LumaWave and already supports chunked iteration and segmentation (`slice`), reducing adapter code.
- Aggregate composition exists natively (`AggregateBus`, `CompositeBus`), so orchestration can remain LumaWave-native.
- `LightBus` and one-pixel `IPixelBus` implementations can back `Light` outputs while still preserving a dedicated logical-light descriptor path.

Allowed PicoLED wrappers:

- Metadata-only wrappers for descriptor provenance, diagnostics keys, and mapping intervals.
- No wrapper should duplicate pixel-access or readiness/show APIs already present on `IPixelBus`.

Builder-provider decision:

- Preserve one runtime seam (`IPixelBus`) while allowing many construction strategies via pluggable providers.
- Built-in providers cover stock LumaWave strips/lights/aggregates.
- Module providers extend protocol/transport support without changing A3 runtime orchestration logic.
- Logical output class (`Strip` vs `Light`) remains a PicoLED semantic decision independent of the specific LumaWave primitive used underneath.

## Performance and Safety Constraints

- No dynamic allocation in render hot path except pre-allocated buffers.
- Aggregated output mapping must be O(1) or amortized O(log n) range lookup.
- Busy outputs must not block entire frame indefinitely; apply skip budget.

## Backlog Breakdown

- A3.1 Descriptor schema and parser.
- A3.2 Addressable mapping-view table.
- A3.3 Reconfigure transaction + rollback.
- A3.4 Output telemetry and diagnostic snapshots.
- A3.5 Aggregated output conformance tests.
- A3.6 Module output-builder provider catalog.

## Ticket Seeds (Ready for Tracking)

### A3-T1 Descriptor Schema and Validator

- Story: Implement output descriptor schema parsing with semantic validation.
- Depends on: A2-T2.
- Deliverables:
    - descriptor DTOs,
    - schema validation,
    - semantic validator for protocol/transport/class constraints.
- DoD:
    - invalid descriptors rejected with stable error codes.

### A3-T2 Addressable Mapping Views

- Story: Build deterministic precomputed mapping views for addressable outputs.
- Depends on: A3-T1.
- Deliverables:
    - mapping interval/chunk table,
    - range-to-`PixelView` lookup path,
    - disabled/miss accounting.
- DoD:
    - cross-output range tests pass for contiguous, sliced, and aggregated mappings.

### A3-T3 Show Scheduler and Busy Skip Policy

- Story: Implement readiness-gated show scheduler with bounded skip behavior.
- Depends on: A3-T2.
- Deliverables:
    - show scheduling loop,
    - skip budget policy,
    - diagnostics emission for prolonged busy outputs.
- DoD:
    - busy outputs do not stall render loop.

### A3-T4 Reconfigure Transaction Engine

- Story: Implement runtime reconfiguration state machine with rollback safety.
- Depends on: A3-T1, A3-T2.
- Deliverables:
    - transaction states,
    - candidate runtime build,
    - atomic swap + rollback path.
- DoD:
    - failed reconfigure preserves previous valid runtime.

### A3-T5 Output Telemetry Surface

- Story: Expose output runtime counters/timings for diagnostics and query APIs.
- Depends on: A3-T3.
- Deliverables:
    - counter model,
    - timing histogram summaries,
    - snapshot projection.
- DoD:
    - telemetry visible in diagnostics read model and serial snapshot.

### A3-T6 Aggregated Output Conformance

- Story: Validate aggregated output semantics against resolver and show behavior.
- Depends on: A3-T2, A3-T3.
- Deliverables:
    - conformance tests,
    - edge-case coverage (disabled member, uneven lengths, partial ready).
- DoD:
    - aggregation behavior is deterministic and documented.

### A3-T7 Sub-Segment Surface Windows

- Story: Implement strip windows into larger output views (`PixelView::slice`) with stable local indexing.
- Depends on: A3-T2.
- Deliverables:
    - windowed view mapping,
    - bounds validation,
    - resolver integration tests.
- DoD:
    - sub-segment writes mutate only intended output range.

### A3-T8 Multi-Output Spanning Surfaces

- Story: Implement logical strip surfaces composed of multiple physical output members.
- Depends on: A3-T2, A3-T3.
- Deliverables:
    - member mapping table,
    - deterministic show fan-out,
    - split-boundary index tests.
- DoD:
    - contiguous logical writes correctly cross member boundaries.

### A3-T9 Direct Topology Mapping Integration

- Story: Implement direct topology consumption in resolver pipelines without adding 2D behavior to `PixelView`.
- Depends on: A3-T2.
- Deliverables:
    - topology input contract for resolver build,
    - coordinate-to-index mapping integration tests,
    - explicit guardrail that `PixelView` remains linear/chunked only.
- DoD:
    - topology-enabled mappings work without introducing `PixelView` 2D APIs.

### A3-T10 PixelView Iterator + Palette API Compatibility

- Story: Adopt LumaWave `PixelView` iterators and validate compatibility with palette APIs requiring output iterators.
- Depends on: A3-T2, A3-T9.
- Deliverables:
    - integration on existing mutable/const iterators over logical pixel space,
    - integration tests with palette fill/transform paths,
    - iterator lifetime documentation.
- DoD:
    - palette operations run on LumaWave `PixelView` without requiring contiguous single-buffer backing.

### A3-T11 Output Builder Provider Registry

- Story: Add registry for built-in and module-contributed `IOutputBuilderProvider` implementations.
- Depends on: A3-T1, A7.2.
- Deliverables:
    - provider registration and ownership API,
    - deterministic provider resolution,
    - diagnostics surface for active providers.
- DoD:
    - custom module provider can construct `IPixelBus` for matching descriptors.

### A3-T12 Custom Protocol/Transport Construction Path

- Story: Support module-defined protocol/transport descriptor payloads mapped to provider-specific builders.
- Depends on: A3-T11.
- Deliverables:
    - extensible descriptor payload model,
    - ambiguity/not-found validation codes,
    - reconfigure-time conformance tests.
- DoD:
    - module-provided custom protocol+transport outputs pass build, show, and rollback tests.

## Acceptance Criteria

- Resolver correctness proven with cross-output segment tests.
- Reconfigure preserves system responsiveness and does not corrupt buffers.
- `show()` behavior remains deterministic under mixed ready/busy outputs.
- Module-provided protocol/transport builders can add new output types without changes to core A3 orchestration code.
- Core 0 reconfigure commands are applied on Core 1 without out-of-order runtime swaps.

## Test Plan (Minimum)

- Unit:
    - descriptor semantic validation.
    - resolver lookup and local-index correctness.
    - show skip-budget policy behavior.
- Integration:
    - reconfigure during active render loop.
    - mixed busy/ready outputs over sustained frames.
    - Core 0 command burst while Core 1 renders at target FPS.
- Conformance:
    - aggregated output mapping and show semantics matrix.
    - committed-state vs render-applied-state ordering parity.

## Open Decisions

- Whether skip budget thresholds are global or per-output configurable.
- Whether reconfigure supports dry-run validation mode for UI planning.
- Whether PicoLED should expose both `AggregateBus` (non-owning) and `CompositeBus` (owning) in descriptor model or standardize on one runtime ownership policy.
- Whether `builderProviderId` should be mandatory for module-defined custom protocol/transport descriptors.
