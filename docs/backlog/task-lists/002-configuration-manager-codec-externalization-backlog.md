# PicoLED ConfigurationManager Codec Externalization Backlog

Purpose: refactor `ConfigurationManager` from a JSON-owning persistence gateway into a format-agnostic document store so each consuming manager or module owns its own serialization, deserialization, validation, defaults, and on-disk format decisions.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Audit Summary

The current `ConfigurationManager` mixes three separate responsibilities:

- filesystem lifecycle and atomic file replacement,
- document naming and persistence policy under `/config`,
- JSON parsing and JSON materialization through an internal shared `JsonDocument` scratch buffer.

That coupling creates several concrete problems in the current codebase:

- `ConfigurationManager::read()` returns a borrowed `JsonObject` backed by one shared mutable `doc_`, so the result is ephemeral and unsafe to retain across async boundaries.
- `ConfigurationManager::read<T>()` and `write<T>()` hardwire persistence to `IsJsonSerializable`, which makes JSON the mandatory storage contract even when the owning consumer should decide how a document is encoded.
- Defaults, validation, migration, and codec policy are split between consumer types and the manager, so ownership is not cleanly aligned with the actual state owner.
- The current `moduleName -> /config/<name>.json` assumption makes JSON file shape part of the persistence gateway instead of a consumer choice.
- Future work already needs `ConfigurationManager` to become more transport- and platform-neutral for the Arduino-removal backlog, and the current ArduinoJson dependency pushes in the opposite direction.

The current implementation is still acceptable as a short-term bootstrap path, but it is the wrong long-term seam for a system where module and manager ownership is supposed to be explicit.

## Refactor Goal

Keep `ConfigurationManager` as the single persistence gateway for config documents, but narrow its responsibility to:

- filesystem readiness,
- document-path policy under `/config`,
- atomic replace-on-write behavior,
- existence, removal, and raw document read or write operations,
- eventual filesystem synchronization or mutex policy.

Move the following responsibilities to the consuming owner of each config domain:

- serialization,
- deserialization,
- schema defaults,
- validation,
- version migration,
- choice of storage format and file naming convention when a domain needs something other than the current default JSON shape.

In this document, "consumer" means the owning runtime service for a config domain, such as `RenderingManager`, `App` for `device`, or a dedicated future store class. It does not mean arbitrary callers or transport adapters.

## Target Ownership Model

The ownership boundary should be:

- `ConfigurationManager` owns persistence mechanics.
- The domain owner owns document meaning.
- Transport adapters own request and response translation only.

That means:

- `RenderingManager` should decide how `outputs`, `segments`, and `render-state` are encoded and decoded.
- `App` or a future `DeviceConfigStore` should decide how `device` is encoded and decoded.
- A future preset or catalog store should be free to choose JSON, text, binary, or another explicit format without teaching `ConfigurationManager` about that codec.

This preserves the state-ownership rule from `docs/usage/app-state-ownership.md`: the filesystem is still backing storage, not the authority. The authoritative owner remains the runtime manager or module that interprets the persisted bytes.

## Design Rules

1. `ConfigurationManager` must stop returning borrowed JSON views.
2. `ConfigurationManager` should expose owning raw payload results, not `JsonObject` references.
3. Codec helpers should live with the owning domain type or in a domain-specific store helper, not inside `ConfigurationManager`.
4. A config domain may keep using JSON, but JSON should be a consumer choice rather than a manager-wide requirement.
5. Defaults and migrations should run after raw document read and before the owning domain commits the decoded value into live state.
6. Callers should continue to go through `ConfigurationManager` for persistence instead of opening files directly.
7. Any future filesystem guard or mutex belongs at the persistence gateway, not inside per-domain codecs.

## Proposed API Direction

The exact types can be adjusted during implementation, but the direction should look like this:

```cpp
class ConfigurationManager
{
  public:
    explicit ConfigurationManager(FS& filesystem, const char* configPath);

    bool begin();
    [[nodiscard]] bool ready() const;

    [[nodiscard]] ConfigDocument readDocument(std::string_view documentKey);
    bool writeDocument(std::string_view documentKey, std::span<const uint8_t> content);
    bool removeDocument(std::string_view documentKey);
};

struct ConfigDocument
{
    bool exists = false;
    std::vector<uint8_t> content;
};
```

The important part is that the persistence gateway returns owned payload data rather than a borrowed parsed view. Text codecs can still convert those bytes to and from UTF-8 or other string representations at the consumer boundary.

Consumer-side code should then become explicit about its codec:

```cpp
ConfigDocument document = configurationManager.readDocument("outputs.json");
OutputsConfig config = OutputsConfigJsonCodec::decode(document);

std::vector<uint8_t> encoded = OutputsConfigJsonCodec::encode(config);
configurationManager.writeDocument("outputs.json", encoded);
```

Read operations should continue returning an owning container so callers receive stable payload storage. Write operations should accept a span view so callers can persist bytes from any contiguous buffer without forcing an extra `std::vector<uint8_t>` materialization at the call boundary.

The project does not need to standardize on one codec-helper naming pattern up front. A domain can use:

- `JsonContractTraits<T>` when that remains useful,
- a dedicated `*Codec` helper,
- a dedicated `*Store` class that owns both persistence and decode or encode policy for one domain.

What matters is that the codec belongs to the state owner, not to `ConfigurationManager`.

## Format Policy

Phase 1 should preserve current on-disk behavior for existing documents unless a domain has a clear reason to change it.

- Existing config files may remain under `/config/*.json` during the migration.
- The refactor should not force an immediate file extension change.
- The refactor should make extension and encoding policy explicit at the consumer boundary so future domains are not locked to JSON by default.

This is a deliberate migration choice. The immediate goal is ownership cleanup and lifetime safety, not churn for every existing config file.

## Non-Goals

- Do not reintroduce a monolithic root `cfg.json` document.
- Do not allow random runtime code to bypass `ConfigurationManager` and manipulate the filesystem directly.
- Do not make transport adapters responsible for persistence codecs.
- Do not require every config domain to stop using JSON.
- Do not couple this refactor to a broader preset, catalog, or rendering-state redesign.
- Do not block the Arduino-removal backlog on a perfect final naming scheme for the persistence types.

## Migration Strategy

The migration should be incremental and low-risk.

1. Add raw document read or write support to `ConfigurationManager` first.
2. Migrate one consumer at a time to explicit domain-owned codec helpers.
3. Keep legacy typed `read<T>()` and `write<T>()` only as temporary shims during the migration window.
4. Remove the internal `JsonDocument doc_` and the raw `JsonObject` API once all in-tree consumers are off the old path.
5. Tighten tests around corrupt data, missing files, and atomic replace behavior after the old JSON-owning path is removed.

The migration order should prefer the smallest authoritative owners first so the pattern is proven before applying it to multi-document domains.

## Recommended Consumer Pattern

Each persistent state owner should own three explicit steps:

1. Read raw persisted content from `ConfigurationManager`.
2. Decode and validate that content into the domain DTO or aggregate.
3. Apply defaults or migrations before committing the value into live runtime state.

On write, the same owner should:

1. Snapshot or assemble the authoritative DTO.
2. Encode it into the chosen storage format.
3. Hand the opaque payload to `ConfigurationManager` for atomic persistence.

This keeps control-plane state ownership consistent with the existing CQRS and rendering ownership rules: the runtime owner decides meaning, and the persistence gateway only moves bytes safely.

## Backlog Phases

## Phase A - Introduce Raw Document Persistence

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFG-01 | todo | Add owned raw document read support to `ConfigurationManager` | none | `ConfigurationManager` can return an owning payload result without exposing `JsonObject` or `JsonDocument` lifetime hazards |
| CFG-02 | todo | Add raw document write and delete operations with existing atomic replace behavior | CFG-01 | Consumers can persist opaque document content through `ConfigurationManager` without using JSON-specific APIs |
| CFG-03 | todo | Preserve current `/config` path policy while making document keys explicit at the call site | CFG-01 | Callers stop assuming `moduleName` always implies a manager-owned JSON codec path |

## Phase B - Externalize Consumer Codecs

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFG-04 | todo | Extract the `device` config codec from `ConfigurationManager` call sites into an explicit owner-side helper | CFG-01, CFG-02 | `App` or a dedicated device store reads raw content, decodes it, and writes encoded output without `ConfigurationManager::read<T>()` |
| CFG-05 | todo | Extract `RenderingManager` persistence for `outputs`, `segments`, and `render-state` into explicit owner-side codecs | CFG-01, CFG-02 | Rendering-domain persistence is owned entirely by rendering-side helpers rather than typed `ConfigurationManager` APIs |
| CFG-06 | todo | Migrate any remaining module-owned config reads or writes to explicit consumer codecs | CFG-04, CFG-05 | In-tree config domains no longer require `ConfigurationManager` JSON templates |

## Phase C - Remove JSON Ownership From ConfigurationManager

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFG-07 | todo | Remove the internal shared `JsonDocument doc_` scratch buffer | CFG-06 | `ConfigurationManager` no longer stores parsed JSON state internally |
| CFG-08 | todo | Remove raw `JsonObject` read or write APIs and typed `read<T>()` or `write<T>()` helpers | CFG-06, CFG-07 | `ConfigurationManager` is format-agnostic and no longer depends on `IsJsonSerializable` for persistence APIs |
| CFG-09 | todo | Update tests to target raw persistence semantics plus consumer-owned codec roundtrips | CFG-07, CFG-08 | `ConfigurationManager` tests cover file existence, atomic replace, and corrupt-read behavior; domain tests cover codec correctness |

## Phase D - Align With Filesystem Abstraction Work

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFG-10 | todo | Align the narrowed `ConfigurationManager` with the project-owned filesystem interface from the Arduino-removal backlog | CFG-08, ARD-09, ARD-10, ARD-11 | The persistence gateway is already codec-free before the filesystem adapter migration lands |
| CFG-11 | todo | Add explicit filesystem-guard strategy for multi-task config access after codec removal | CFG-08 | Concurrency protection covers raw document operations without entangling domain codecs |

## Verification Gates

- Native tests remain green after each migration step.
- Existing on-disk JSON documents continue to roundtrip unchanged until a domain explicitly opts into a new format.
- No production code retains borrowed parsed config views across async boundaries.
- `ConfigurationManager` tests verify persistence mechanics only, while domain tests verify codec behavior.
- The refactor does not weaken the single-persistence-gateway rule from `app-state-ownership.md`.

## Exit Criteria

This backlog is complete when:

- `ConfigurationManager` owns persistence mechanics only.
- No `ConfigurationManager` public API exposes `JsonObject`, `JsonDocument`, or `IsJsonSerializable`-coupled helpers.
- Every persisted config domain has an explicit owner-side codec or store helper.
- Existing JSON-based domains continue to work through consumer-owned JSON codecs.
- A future domain can choose a non-JSON on-disk format without changing `ConfigurationManager`.