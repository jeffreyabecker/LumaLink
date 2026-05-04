# RenderingManager State Residency Refactor Backlog

Purpose: define the implementation work to reduce long-lived RAM retained by `RenderingManager` by replacing always-live full-document caches with compact topology indexes, on-demand configured-state loading, and mutation paths that do not clone whole state collections for single-record changes.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `src/RenderingManager.h`
- `src/RenderingManager.cpp`
- `src/RenderingConfigs.h`
- `modules/http/firmware/RenderingService.h`
- `modules/http/firmware/RenderingService.cpp`
- `modules/effects_core/firmware/scenes/SceneApplicationService.h`
- `modules/effects_core/firmware/scenes/SceneApplicationService.cpp`
- `src/render/RenderCommand.h`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/02-coding-guidelines.md`

## Current State

- `RenderingManager` currently retains three full persisted state mirrors in RAM for the life of the process:
  - `OutputsConfig outputsConfig_`
  - `SegmentConfig segmentConfig_`
  - `std::vector<ConfiguredRenderSegmentState> configuredSegments_`
- `begin()` eagerly loads all three persisted documents, normalizes the configured segment set against the current segment-definition catalog, and then keeps those normalized results resident.
- HTTP rendering adapters and scene-application code read those in-memory structures directly through `outputsConfig()`, `segmentConfig()`, and `configuredSegments()`.
- Single-record mutation paths such as `addOutput()`, `removeOutput()`, `addSegmentDefinition()`, `removeSegmentDefinition()`, `upsertSegment()`, and `removeSegment()` currently clone one or more whole collections before writing the updated documents.
- `ConfiguredRenderSegmentState` is the heaviest resident structure because each entry may own:
  - a segment key string
  - a palette source string
  - a palette-parameter `JsonDocument`
  - a vector of effect stages
  - one `JsonDocument` per stage for normalized parameter values
- The current public query surface therefore couples RAM residency to read convenience rather than to the minimal data actually required for command planning or validation.

## Problem Statement

The current `RenderingManager` ownership model keeps more render-control state resident in RAM than a memory-limited target should carry during steady-state operation.

That creates several issues:

- the steady-state RAM cost scales with active segment count and authored effect complexity rather than with the minimal topology needed for control correctness
- transient RAM spikes during mutation are larger than necessary because whole vectors are copied to change a single record
- adapter read convenience is forcing the manager to remain a full in-memory projection of persisted state
- `JsonDocument`-heavy segment state is retained even when no active caller is reading or mutating most segments
- future creative or scene-driven workflows will worsen the problem if they continue depending on full resident configured-state snapshots

## Implementation Goal

Land a `RenderingManager` design with these properties:

- output and segment-definition topology remain manager-owned control-side truth
- compact indexes needed for validation and routing may remain resident in RAM
- configured segment payloads become document-backed and load on demand instead of staying fully resident
- query consumers receive explicit read models rather than raw references to the manager's private caches
- single-segment mutations update only the affected record plus any required compact indexes
- full-document rewrites and full-vector cloning stop being the default mutation strategy for per-segment changes
- render-command publication semantics remain batch-atomic and externally unchanged
- scene application and HTTP adapters continue working through manager-owned seams without taking ownership of persistence or codec logic

## Scope Guardrails

- Keep `RenderingManager` as the authoritative control-side owner for outputs, segment definitions, configured segment intent, global light state, and global brightness.
- Do not move render-side runtime ownership back out of `RenderPipeline`.
- Do not fold scene-authored parameter coercion or effect-family policy back into `RenderingManager`.
- Do not reintroduce typed `ConfigurationManager` helpers or trait-based persistence abstractions.
- Keep persistence as manager-owned raw document reads and writes plus owner-local codec logic.
- Avoid frontend work in this task. If HTTP payloads or controller DTOs change, keep the work limited to backend contracts and documentation.
- Keep batch publication semantics to the render queue stable.
- Prefer an incremental refactor with compatibility seams over a flag day rewrite.

## Key Design Shift

The main correction is to stop treating the private members of `RenderingManager` as the public query model.

The intended split is:

- `RenderingManager` owns persisted rendering intent and compact control-side indexes
- adapter-facing read models are explicit projections loaded from compact indexes or per-record document reads
- full configured segment payloads are loaded only when a command, query, or scene-application path actually needs them

## Target Architecture

### Runtime ownership

- `RenderingManager` owns:
  - global light intent
  - global brightness intent
  - output descriptor persistence and compact output index
  - segment-definition persistence and compact segment-definition index
  - configured segment persistence and a compact active-segment index
- `RenderPipeline` continues to own live applied render state only.
- `RenderingService` and `SceneApplicationService` consume explicit query or load seams instead of direct references to private cached vectors.

### Resident state model

- Keep a compact resident output index containing only the data needed for:
  - output existence checks
  - bounds validation
  - title and output-type summaries for list/read APIs
- Keep a compact resident segment-definition index containing only the data needed for:
  - segment existence checks
  - curated state
  - output-run routing and validation
  - lightweight list/read summaries
- Replace the resident `configuredSegments_` payload vector with a compact active-segment index containing only:
  - `segmentKey`
  - active or present flag
  - optionally lightweight summary fields if required by common list APIs
- Preserve the existing `JsonDocument`-bearing payload fields on full configured render payload types where they are semantically required; the phase-one change is to keep those payload shapes out of the compact resident summaries rather than to strip JSON-backed authored values from the persisted model.
- Load full configured-segment payloads from persistence on demand for:
  - single-segment read
  - scene application to a target segment
  - command planning for changed segments
  - normalization or migration routines

### Phase-one resident type sketch

- Output resident summary should be a lightweight rendering-domain type carrying only the fields required for validation and common read routing, such as:
  - `outputKey`
  - optional display `title`
  - output `type`
  - output `length`
- Segment-definition resident summary should be a lightweight rendering-domain type carrying only the fields required for legality checks and common summaries, such as:
  - `segmentKey`
  - `title`
  - `curated`
  - segment runs used for output routing and bounds validation
- Active configured-segment resident summary should be a lightweight rendering-domain type centered on:
  - `segmentKey`
  - active or present identity
- Full payload types remain the existing rendering payload structures such as `OutputDefinition`, `SegmentDefinitionConfig`, `ConfiguredRenderSegmentState`, and related stage or parameter-bearing types, including their justified `JsonDocument` fields.

### Persistence shape

- Preserve current logical document boundaries for the first pass unless a follow-up phase proves a better split is needed:
  - `rendering/outputs.msgpack`
  - `rendering/segments.msgpack`
  - `rendering/render-state.msgpack`
- In the first pass, allow `render-state.msgpack` to remain the persisted authoritative store while moving reads and writes toward targeted in-memory handling.
- The staged rollout boundary for phase one is explicit:
  - reduce `configuredSegments_` residency first
  - keep `outputsConfig_` and `segmentConfig_` temporarily resident only as migration seams while query callers and topology mutation paths are moved over to compact resident summaries and explicit load seams
- Defer any document-per-segment persistence split until after the read-model and mutation seams are decoupled from full resident vectors.

### Query model

- Add explicit manager-owned query methods for:
  - listing output summaries
  - finding one output by key
  - listing segment-definition summaries
  - finding one segment definition by key
  - finding one configured segment by key with on-demand load
  - listing active segment summaries without returning full `JsonDocument` payloads by default
- Remove adapter dependence on `const OutputsConfig&`, `const SegmentConfig&`, and `std::span<const ConfiguredRenderSegmentState>` as the long-term end state.

### Operation-scoped snapshot pattern

- Each logical `RenderingManager` operation should establish the document snapshot boundary once, then reuse that local snapshot for the rest of the call.
- Operations that can satisfy their work from compact resident summaries alone should not load full persisted payloads.
- Operations that need full payload detail should load the owning document once per call, extract or mutate the local record set they need, then persist once.
- In phase one, that means:
  - output and segment-definition list or validation paths should prefer compact resident summaries
  - full output or segment-definition read responses may load the owning persisted document once per request when the exact response shape requires full payload detail
  - configured-segment lookup, scene application, normalization, and command planning may load `rendering/render-state.msgpack` once per call and then work against that local snapshot
  - configured-segment upsert or remove should load the monolithic render-state document once, mutate the local snapshot, persist once, update the compact active index, and then publish one ordered render-command batch
- Repeated ad hoc `ConfigurationManager::readDocumentModel(...)` calls inside the same logical manager operation are explicitly out of bounds for this design.

### Mutation model

- For output and segment-definition writes:
  - update the relevant compact index
  - persist the owning document
  - publish the corresponding render-command batch
- For configured-segment writes:
  - load or derive only the affected segment record
  - merge the change
  - persist the updated configured-state document
  - update the compact active-segment index
  - publish only the required render-command batch
- Keep output-removal cascade behavior explicit: removing an output must still remove mapped segment definitions and any active configured segment records that depend on them.

## Task List

### 1. Document the target ownership split

- Status: `done`
- Update `docs/usage/app-state-ownership.md` so it no longer implies that `RenderingManager` must keep full output, segment-definition, and configured-segment payload collections resident in RAM.
- Describe the new intended split between:
  - compact resident indexes
  - persisted documents
  - query-time loaded configured segment records
- Remove stale preset-store references while touching the ownership inventory.

### 2. Define the compact resident data model

- Status: `done`
- Add explicit lightweight types for the data that must remain resident in `RenderingManager`.
- Keep these types next to the rendering domain rather than embedding anonymous shape changes inside the manager.
- The first pass should separate at least:
  - output summary or validation data
  - segment-definition summary or validation data
  - active-segment index entries
- Preserve existing `JsonDocument`-bearing payload fields where they are semantically required, but keep those payload shapes out of the compact resident summaries.

### 2A. Document the phase-one persisted shape and rollout boundary

- Status: `done`
- Record that phase one keeps `rendering/render-state.msgpack` monolithic.
- Record that `configuredSegments_` is the first residency target, while `outputsConfig_` and `segmentConfig_` may remain temporarily resident only as migration seams.

### 2B. Define the operation-scoped snapshot pattern

- Status: `done`
- Record which operations should satisfy work from resident summaries and which operations may load a persisted document once per call for full payload detail.
- Forbid repeated ad hoc document reloads inside the same logical manager operation.

### 3. Introduce explicit query seams on RenderingManager

- Status: `todo`
- Add explicit methods that expose manager-owned read models instead of references to private config containers.
- Keep the first pass additive so downstream callers can migrate incrementally.
- Recommended seams:
  - `listOutputs()` or equivalent summary view
  - `findOutput(...)`
  - `listSegmentDefinitions()` or equivalent summary view
  - `findSegmentDefinition(...)`
  - `findConfiguredSegment(...)` with on-demand load
  - `listConfiguredSegmentSummaries()` if required by current callers
- Avoid exposing new raw container references from those methods.

### 4. Migrate HTTP rendering reads to the new query seams

- Status: `todo`
- Refactor `modules/http/firmware/RenderingService.cpp` to stop depending on direct access to `outputsConfig()`, `segmentConfig()`, and `configuredSegments()`.
- Preserve current external API behavior while changing only the internal access path.
- Keep validation logic in the rendering domain or service layer, not in controllers.

### 5. Migrate scene application reads to the new query seams

- Status: `todo`
- Refactor `SceneApplicationService` to stop scanning the resident `configuredSegments()` span and segment-definition vector directly.
- Use explicit manager queries for:
  - segment existence
  - segment-definition legality
  - current configured-segment load
- Preserve scene-application behavior and current mutation semantics.

### 6. Replace configuredSegments_ with a compact active-segment index

- Status: `todo`
- Remove the always-live `std::vector<ConfiguredRenderSegmentState> configuredSegments_` end state from `RenderingManager`.
- Introduce a resident index that tracks only active configured segment identity plus any minimal summary data required for common queries.
- Add helper functions to load one configured segment record from persistence when needed.
- Keep normalization logic during `begin()` but have it populate the new compact index rather than the full payload vector.

### 7. Stop using whole-vector clones for per-segment updates

- Status: `todo`
- Refactor `upsertSegment()` and `removeSegment()` so they no longer clone the full configured segment collection as the default first step.
- Add focused read-modify-write helpers that operate on the persisted render-state model with the smallest practical in-memory working set.
- Preserve current write failure behavior and render-command publication ordering.

### 8. Reduce whole-document working copies for topology mutations where practical

- Status: `todo`
- Audit `addOutput()`, `removeOutput()`, `addSegmentDefinition()`, and `removeSegmentDefinition()` for unnecessary full-collection copying.
- Keep correctness first for output-removal cascade cases, but reduce duplication where a smaller working set or in-place rebuild is sufficient.
- If full-document rebuild remains necessary for the persisted shape, ensure the resident indexes still avoid duplicated long-lived state after commit.

### 9. Rework begin() around index hydration instead of full cache hydration

- Status: `todo`
- Refactor `begin()` so it:
  - loads persisted documents
  - normalizes any invalid configured-segment references against known segment definitions
  - writes back normalized persisted state when needed
  - hydrates compact resident indexes only
  - publishes full render state from compact indexes plus on-demand record loads where required
- Keep constructor behavior lightweight and continue performing cache or index initialization only in `begin()`.

### 10. Keep full-state publication compatible with the new model

- Status: `todo`
- Rework `publishFullState()` and `appendSegmentSnapshot()` so they can operate without a resident full configured-segment payload vector.
- Ensure startup publication still sends:
  - all outputs
  - global light state
  - global brightness
  - curated or runtime segments with the correct configured payload
- Permit temporary on-demand loads during startup publication if necessary.

### 11. Decide whether render-state persistence stays monolithic in phase one

- Status: `todo`
- Make an explicit phase-one decision on persisted shape.
- Recommended first pass:
  - keep `render-state.msgpack` monolithic
  - refactor query and mutation seams first
  - evaluate document-per-segment persistence only after resident-state reduction lands
- If document-per-segment persistence is chosen later, write that as a follow-up backlog item rather than broadening this first pass.

### 12. Add focused tests for memory-oriented behavior changes

- Status: `todo`
- Add tests that confirm:
  - `begin()` hydrates indexes correctly from persisted documents
  - configured segment queries still work without a resident full payload vector
  - topology mutations preserve cascade behavior
  - scene application still loads and applies existing segment state correctly
  - render-command batches remain correct for output, segment-definition, and configured-segment changes
- Prefer narrow tests that validate behavior and ownership boundaries over approximate RAM-size assertions.

### 13. Remove compatibility accessors once downstream callers migrate

- Status: `todo`
- Remove or deprecate `outputsConfig()`, `segmentConfig()`, and `configuredSegments()` after HTTP and scene consumers no longer require them.
- Keep the public `RenderingManager` surface centered on explicit mutation and query methods rather than raw config-container access.

## Suggested Delivery Order

1. Update ownership docs and define the compact resident model.
2. Add additive query seams to `RenderingManager`.
3. Migrate `RenderingService` and `SceneApplicationService` to those seams.
4. Replace `configuredSegments_` with a compact active-segment index.
5. Refactor configured-segment mutation paths to stop cloning whole vectors.
6. Rework `begin()` and full-state publication around index hydration.
7. Remove compatibility accessors after downstream migration and tests land.

## Open Questions

- What is the minimum configured-segment summary data needed for current HTTP consumers without loading full `JsonDocument` payloads?
- Is a compact resident output summary sufficient for all current validation paths, or do some output mutations still require the full persisted output definition in RAM?
- Should phase one preserve exact response payload shapes for current rendering read APIs even if the manager internally shifts to summary-plus-detail seams?
- Does the native app require any diagnostics path that implicitly depends on direct access to the full resident configured-segment vector?

## Non-Goals For This Backlog

- Reworking `CatalogManager` memory residency in the same change.
- Reworking render-side `RenderPipeline` ownership.
- Adding browser-side cache changes.
- Introducing PSRAM-specific behavior.
- Changing scene-library persistence shape.