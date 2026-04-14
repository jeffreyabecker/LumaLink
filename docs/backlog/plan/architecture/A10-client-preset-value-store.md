# A10 — Client Preset Value Store

## Objective

Define a CQRS-backed storage service that lets Web UI, Serial, and other clients persist rich preset data as opaque string values without making the device responsible for interpreting or applying those presets.

The store is intentionally client-facing:

- the device stores and returns string values,
- the client decides how to interpret the value,
- the client issues normal LumaLink commands to realize the stored preset.

This keeps preset authoring and UI-specific composition flexible while preserving one authoritative command path for actual device state changes.

## Scope

- Opaque string key/value storage for client-owned preset payloads.
- CQRS commands and queries for create, read, update, delete, and list operations.
- Persistent filesystem-backed storage with Core 0 ownership.
- A dedicated module boundary for preset storage rather than folding the feature into `http` or another adapter module.
- Versioning and optimistic concurrency for multi-client safety.
- Control-catalog discovery of store limits and schemas.

## Non-Goals

- Device-side execution of stored preset values.
- Server-side understanding of the stored value schema.
- Partial updates or deep merge of stored values.
- Replacing the existing command/query model with preset-specific mutation shortcuts.

## Required Capabilities

1. Keys and values are both strings at the public contract layer.
2. Keys are limited to 200 characters and may include `/` so clients can organize entries hierarchically.
3. Values are opaque UTF-8 strings and are preserved byte-for-byte from the client's perspective.
4. The store is accessible through the same CQRS layer used by REST, Serial, and DDP adapters.
5. Queries allow listing keys and reading individual values without requiring clients to understand on-disk layout.
6. Commands support upsert and delete with optimistic concurrency so one client does not silently overwrite another.
7. Persistence remains Core 0-owned and follows the same serialized filesystem policy as other configuration domains.
8. Discovery exposes store limits such as `maxKeyLength` and `maxValueBytes`.
9. The store does not become a second state-mutation path; applying a preset still happens through normal commands.

## Design Summary

The preset system should be modeled as a client-owned value store, not as a device-owned preset executor.

It should also be implemented as a separate `preset` module.

- The module owns the preset-store manager, CQRS handler registration, health/status reporting, and catalog publication for this domain.
- Transport modules such as `http`, `serial.control`, and `ddp.control` should expose the same contracts through their adapters, but they should not own preset storage state.
- Keeping preset storage in its own module preserves the repo's module boundary expectations and avoids turning one adapter into the hidden owner of client preset data.

The intended flow is:

1. A client stores a rich preset document under a key path.
2. A client later queries that key and receives the raw string value.
3. The client interprets that value, typically as JSON.
4. The client issues the corresponding LumaLink commands through the normal CQRS command path.

That separation is the point of the design. The device persists data, but does not gain hidden preset semantics outside the command/query contracts.

## Key and Value Rules

### Key rules

- Type: string.
- Length: `1..200` characters.
- Intended encoding: ASCII for v1.
- Recommended allowed characters inside each path segment: `a-z`, `A-Z`, `0-9`, `.`, `_`, `-`.
- `/` is reserved as the hierarchical separator between path segments.
- Keys must not begin or end with `/`.
- Empty path segments are invalid, so `//` is invalid.
- The special path segments `.` and `..` are invalid.
- Keys are unique within the preset store.
- Keys are case-sensitive unless the target filesystem proves otherwise; clients should treat case changes as distinct-but-discouraged.

Rationale:

- A 200-character key leaves enough room for descriptive client-side paths such as `rooms/living/evening/movie-night`.
- Reserving `/` as a structural separator lets clients group presets without adding first-class folder DTOs to the contract.
- Restricting characters within each segment avoids path normalization issues and keeps the on-disk mapping deterministic.

If broader Unicode keys are desired later, they should be added through a separate escaped filename mapping rather than weakening the v1 rules.

### Value rules

- Type: string.
- Meaning: opaque client-owned payload.
- Typical content: serialized JSON describing a UI preset, workflow, scene, or command bundle.
- The firmware does not parse or validate the payload beyond string transport/storage constraints.

Recommended implementation limit:

- `maxValueBytes` should be a compile-time configurable limit advertised through the contract catalog.
- A practical default is `4096` bytes.

The value limit is not part of the logical data model, but it is necessary to keep memory use, adapter envelopes, and filesystem writes bounded on embedded targets.

## CQRS Contract Surface

Provider id:

- `preset`

Recommended contract ids:

- `preset.store.list`
- `preset.store.get`
- `preset.store.put`
- `preset.store.delete`

### Query DTOs

```cpp
struct ListPresetEntriesQuery
{
    std::optional<std::string> prefix;
    uint16_t limit = 64;
    std::optional<std::string> cursor;
};

struct GetPresetEntryQuery
{
    std::string key;
};
```

### Command DTOs

```cpp
struct PutPresetEntryCommand
{
    std::string key;
    std::string value;
    std::optional<uint32_t> expectedEntryVersion;
};

struct DeletePresetEntryCommand
{
    std::string key;
    std::optional<uint32_t> expectedEntryVersion;
};
```

### Read models

```cpp
struct PresetEntrySummary
{
    std::string key;
    uint32_t entryVersion = 0;
    uint32_t valueBytes = 0;
};

struct PresetStoreCatalogReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t maxKeyLength = 200;
    uint32_t maxValueBytes = 4096;
    std::vector<PresetEntrySummary> entries;
    std::optional<std::string> nextCursor;
};

struct PresetEntryReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string key;
    bool found = false;
    uint32_t entryVersion = 0;
    std::string value;
};
```

Design notes:

- `list` does not return values by default; values may be large and opaque.
- `get` returns a single value by key.
- `found` keeps not-found semantics on the query side without inventing mutation-like behavior.
- `expectedEntryVersion` prevents blind overwrite and blind delete.

## Filesystem Storage Model

The store should use a directory-backed file-per-entry layout rather than one monolithic JSON map.

Recommended layout:

```text
data/config/preset-store/
  rooms/
    living/
      sunset-room
      movie-night
  lab/
    workbench-test
```

Each key maps to a relative path under `preset-store/`.

Examples:

- `rooms/living/sunset-room` -> `data/config/preset-store/rooms/living/sunset-room`
- `lab/workbench-test` -> `data/config/preset-store/lab/workbench-test`

Only the final path segment is the entry filename. Parent segments are directory names derived directly from the hierarchical key.

Each file stores a small JSON envelope:

```json
{
  "schemaVersion": 1,
  "key": "rooms/living/sunset-room",
  "entryVersion": 12,
  "value": "{\"name\":\"Sunset Room\",\"commands\":[...] }"
}
```

Why file-per-entry:

- avoids rewriting a large monolithic file for one preset change,
- aligns naturally with hierarchical key paths,
- supports targeted reads and deletes,
- reduces write amplification for opaque values,
- keeps list and get operations straightforward.

Why keep a JSON envelope instead of raw value bytes:

- preserves per-entry versioning,
- allows future metadata extension,
- gives corruption checks by comparing derived path to embedded key,
- avoids coupling versioning to filesystem metadata semantics.

Directory policy:

- `put` creates missing parent directories as needed.
- `delete` removes the leaf entry only; empty parent-directory cleanup is optional implementation detail and not part of the external contract.
- `list` walks the subtree and returns canonical `/`-separated keys regardless of the underlying filesystem API.

## Persistence and Atomicity

- `PresetStoreManager` owns persistence for this domain.
- Adapters, modules, and clients never manipulate preset files directly.
- Writes execute on Core 0 only.
- Update flow uses serialize-to-temp, verify, and rename semantics.
- Temp writes should use a fixed internal temp filename in the target parent directory rather than a suffixed temp name derived from the key path.

Recommended write sequence:

1. Validate command.
2. Ensure parent directories exist for the target key path.
3. Serialize envelope to fixed temp file in the target parent directory.
4. Flush/close temp file.
5. Rename temp file onto target key path.
6. Increment store state version and entry version exactly once on success.

Delete sequence:

1. Validate key and expected version.
2. Remove target file.
3. Increment store state version exactly once on success.

## Ownership and Execution Model

Authoritative owner:

- `PresetStoreManager` on Core 0.

Hosting boundary:

- `PresetStoreManager` should live under a separate `preset` module rather than being embedded in the `http` module or another transport host.
- The `preset` module owns lifecycle, dependency wiring, and contract registration for this storage domain.

Application-layer service:

- `PresetStoreControlService` or equivalent CQRS handlers bound to the command/query buses.

Adapter rule:

- REST, Serial, and DDP adapters remain thin and call the same preset store contracts.

Ownership rule:

- The preset store is a persistence domain, not a render/runtime domain.
- Core 1 should never read or mutate preset-store files directly.
- A client that wants to apply a stored preset must fetch the value and then issue normal render/system commands.

This preserves the repo-wide rule that Core 0 owns control intent and persistence while Core 1 owns rendering application.

## Validation and Conflict Model

### Validation

`PutPresetEntryCommand` should fail when:

- key is empty,
- key exceeds 200 characters,
- key contains disallowed characters,
- key begins or ends with `/`,
- key contains `//`,
- key contains `.` or `..` as a path segment,
- value exceeds `maxValueBytes`,
- value is not valid UTF-8.

`GetPresetEntryQuery` and `DeletePresetEntryCommand` should fail when:

- key violates key rules.

### Stable result codes

Recommended stable codes:

- `PRESET_KEY_INVALID`
- `PRESET_VALUE_TOO_LARGE`
- `PRESET_VALUE_INVALID_UTF8`
- `PRESET_ENTRY_NOT_FOUND`
- `PRESET_VERSION_CONFLICT`
- `PRESET_STORAGE_ERROR`

These should still map cleanly into the broader A2 error taxonomy and adapter envelopes.

### Concurrency

Use optimistic concurrency at the entry level:

- omit `expectedEntryVersion` for unconditional upsert,
- provide `expectedEntryVersion` for read-modify-write safety,
- reject stale deletes and updates with `PRESET_VERSION_CONFLICT`.

Global `stateVersion` still increments on every successful mutation so clients can reconcile list views and cache invalidation consistently.

## Query and List Behavior

`ListPresetEntriesQuery` should support:

- optional prefix filtering,
- deterministic ordering by key,
- paging via `limit` and `cursor`.

Prefix filtering should operate on canonical hierarchical keys, so a prefix such as `rooms/living/` returns only that subtree.

List behavior should return summaries only:

- key,
- entry version,
- value length.

This keeps list calls cheap enough for mobile UI and serial transports while allowing a client to fetch full values only when needed.

## Control Catalog and Discovery

The preset provider should publish command/query descriptors into the shared control catalog.

Catalog metadata should expose:

- contract ids,
- request and response schemas,
- provider id `preset`,
- `maxKeyLength=200`,
- `maxValueBytes`,
- hierarchical `/`-separated keys,
- whether paging and prefix filtering are supported.

This allows dynamic clients to build editors and validation rules without out-of-band knowledge.

## UI and Client Usage Model

Expected UI behavior:

1. Query the preset catalog and limits.
2. List available preset keys.
3. Fetch a selected value.
4. Interpret the returned string locally, typically as JSON.
5. Issue normal LumaLink commands to apply the user's chosen state.

Important rule:

- The preset value store is not an alternate mutation API.
- It is a client-owned storage API that sits next to the normal command/query APIs.

This means multiple UI implementations can store different rich payload shapes without forcing the device firmware to standardize those shapes prematurely.

## Integration Contracts

- A10→A2: all preset store operations are CQRS contracts with normal command/query envelopes and version semantics.
- A10→A5: REST, Serial, and DDP expose the same preset store capabilities through thin adapters.
- A10→A6: Web UI treats the store as metadata-driven client storage and continues to apply state through canonical commands.
- A10→A7: the `preset` module is the owning module boundary and publishes health, capability metadata, and control contracts.
- A10→state ownership: Core 0 owns persistence and versioning for the preset store; Core 1 remains uninvolved.

## Backlog Breakdown

- A10.1 Add preset store contract DTOs and JSON schemas.
- A10.2 Implement the separate `preset` module shell, lifecycle wiring, and health reporting.
- A10.3 Implement `PresetStoreManager` with directory-backed persistence and atomic write flow.
- A10.4 Add preset CQRS handlers and catalog registration.
- A10.5 Expose adapter parity across REST, Serial, and DDP.
- A10.6 Add optimistic-concurrency tests and corruption-recovery tests.
- A10.7 Add UI/runtime support for key listing, fetch, save, rename-by-copy, and delete.
- A10.8 Add hierarchical-key validation and subtree listing tests.

## Ticket Seeds

### A10-T1 Preset Store Contracts

- Story: Add transport-agnostic preset store command/query/read-model DTOs with JSON schemas and catalog metadata.
- Depends on: A2-T1.
- DoD:
  - list/get/put/delete contracts are catalog-visible,
  - key limit is defined as 200 in schema and runtime validation,
  - hierarchical `/`-separated key rules are defined in schema/runtime validation,
  - read models include `schemaVersion` and `stateVersion`.

### A10-T2 Directory-Backed Persistence

- Story: Implement file-per-entry preset persistence with fixed-temp atomic writes and entry-version tracking.
- Depends on: A10-T1.
- DoD:
  - one preset mutation rewrites only one entry file,
  - hierarchical key paths create/read/delete the expected subtree entry,
  - write failures do not corrupt existing entries,
  - entry version increments exactly once per successful write.

### A10-T3 Adapter Parity and UI Flow

- Story: Expose preset storage consistently over REST, Serial, and DDP and consume it from the web runtime.
- Depends on: A10-T1, A10-T2, A5-T1.
- DoD:
  - the same key/value flow works across adapters,
  - UI can list, read, save, and delete entries,
  - applying a stored preset still occurs through normal commands rather than a preset-specific bypass.

## Acceptance Criteria

- Clients can store and retrieve opaque string preset values by string key.
- Key validation enforces a 200-character maximum.
- Hierarchical `/`-separated keys round-trip canonically through list/get/put/delete operations.
- The store is queryable and mutable through the shared CQRS system only.
- Listing keys does not require loading every value.
- Multi-client stale writes are detectable through entry-version conflicts.
- The device never needs to understand the stored preset schema in order to preserve and return it correctly.
