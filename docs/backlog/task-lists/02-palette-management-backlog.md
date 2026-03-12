# PicoLED Palette Management Backlog

Purpose: finish palette management as a first-class subsystem so the display stack can ship with stable palette catalog storage, runtime palette resolution, and UI/API integration.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Audit Summary

The current codebase now implements the palette model defined in the rendering and palette vision docs on the firmware/runtime side:

- `default-palettes.json` and active `palettes.json` use the documented catalog shape.
- `PaletteManager` exists under `src/kernel/` and is integrated into kernel startup.
- The render pipeline consumes resolved palettes by stable identifier for both fixed-stop and generator-backed palettes.
- Palette catalog CQRS contracts and kernel-bus handlers support serial-first browse/get/create/update/delete/reorder flows.
- Serial control consumes the shared palette catalog contracts; REST/web adapters remain blocked with the current web/network track.
- The main remaining gap is end-user web UI and end-to-end completion-gate work, not the core palette subsystem itself.

Non-goals for this backlog:

- Do not redesign the palette storage model away from the two-file catalog defined in the vision docs.
- Do not treat wrap, blend, or sampling policy as persisted palette-definition fields.
- Do not build a one-off web-only palette editor that bypasses firmware/runtime contracts.

## Phase A - Storage Model, Schema, and Migration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PAL-01 | done | Add `default-palettes.json` to the firmware config payload | none | Firmware image ships an immutable default palette catalog using the documented `version + palettes[]` shape |
| PAL-02 | done | Replace the legacy active `palettes.json` shape with the documented catalog format | PAL-01 | Active palette file uses `id`, `displayName`, `sortOrder`, and `source` instead of the legacy flat map |
| PAL-03 | done | Add JSON schema files for `default-palettes.json` and active `palettes.json` | PAL-01, PAL-02 | Schema files validate both fixed-stop and generator-backed palette definitions |
| PAL-04 | deferred | Keep legacy flat-map palette migration out of the greenfield repo | PAL-02 | Runtime and tests assume catalog-shaped palette files only; no compatibility path for the old flat map remains in the codebase |
| PAL-05 | done | Define stable validation rules for palette ids, display names, sort order, and source discrimination | PAL-02 | Invalid duplicate ids, malformed stop strings, and ambiguous source objects fail with stable validation results |

## Phase B - Core Palette Domain Model

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PAL-06 | done | Implement the core palette value types (`GradientStop`, palette source variants, palette definition DTOs) | PAL-05 | Shared runtime types match the vision docs and do not depend on ad hoc JSON-only structures |
| PAL-07 | done | Implement stop-string parser and serializer for compact persisted palettes | PAL-06 | Fixed-stop palettes round-trip between compact file storage and runtime stop arrays |
| PAL-08 | done | Implement color decoding for `RRGGBB`, `RRGGBBWW`, and `RRGGBBWWCC` palette stops | PAL-07 | Palette load path expands persisted hex colors into the project runtime color type consistently |
| PAL-09 | done | Implement palette generator parameter DTOs and validation | PAL-06 | Generator-backed palette definitions validate parameter ranges before runtime construction |
| PAL-10 | done | Add native tests for fixed-stop parsing, ordering, duplicate handling, and round-trip serialization | PAL-06, PAL-07, PAL-08 | Native tests cover valid, invalid, and boundary palette definitions |

## Phase C - PaletteManager Service

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PAL-11 | done | Add `PaletteManager.h/.cpp` as a kernel-owned manager service | PAL-06 | Concrete service exists under `src/` and follows manager conventions (`ConfigurationManager&`, lightweight constructor, `begin()`) |
| PAL-12 | done | Load immutable defaults from `default-palettes.json` and seed active catalog on first boot | PAL-01, PAL-11 | Missing active catalog is created from defaults without mutating the shipped defaults file |
| PAL-13 | done | Build in-memory indexes by palette id and ordered catalog view | PAL-11 | Runtime lookups by stable id and UI-friendly ordered enumeration are both supported |
| PAL-14 | done | Implement active catalog persistence for add/update/remove/reorder operations | PAL-02, PAL-11 | Palette edits persist atomically through the existing config filesystem path |
| PAL-15 | done | Add stable fallback behavior for missing/invalid palette references | PAL-12, PAL-13 | Runtime can always resolve a valid fallback palette for segments and effects |
| PAL-16 | done | Add native tests for first-boot seeding, persistence, fallback resolution, and migration | PAL-11, PAL-12, PAL-14, PAL-15 | `pio test -e native` covers the manager lifecycle and storage edge cases |

## Phase D - Runtime Registry and Rendering Integration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PAL-17 | done | Implement a stable palette source registry for fixed-stop and generator-backed sources | PAL-09, PAL-11 | Runtime can resolve palette definitions by source kind and source id without hard-coded call sites |
| PAL-18 | done | Add generator registry bindings for `lw.rainbow`, `lw.random-smooth`, and `lw.random-cycle` | PAL-17 | All documented generator ids resolve to concrete runtime builders with validated params |
| PAL-19 | done | Integrate `PaletteManager` into kernel bring-up and resource ownership | PAL-11 | Palette service begins during kernel startup and can claim/report any hardware/runtime ownership it needs |
| PAL-20 | done | Integrate palette resolution into the render/effect path for segment palette selection | PAL-15, PAL-17 | Render code consumes resolved runtime palettes by stable identifier instead of ad hoc config blobs |
| PAL-21 | done | Add runtime rebind behavior when a selected palette is edited or removed | PAL-14, PAL-20 | Segments/effects rebind safely to updated or fallback palettes without crashes or stale references |
| PAL-22 | done | Complete execution-backlog item `P2-07` with this subsystem | PAL-18, PAL-20 | Static and generated palettes are queryable and runtime-selectable through the actual render pipeline |

## Phase E - Control Contracts, API, and Web UI

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PAL-23 | done | Define CQRS read models and command contracts for palette catalog operations | PAL-13, PAL-14 | Browse, get, create, update, delete, and reorder flows use shared command/query contracts |
| PAL-24 | done | Expose adapter/API palette catalog endpoints and result envelopes | PAL-23 | Serial-first control path can enumerate and mutate the active palette catalog with stable result shapes |
| PAL-25 | blocked | Add REST/web palette catalog endpoints once web adapters are unblocked | PAL-24 | HTTP adapter exposes palette catalog data using the same CQRS contracts as serial |
| PAL-26 | blocked | Build a web palette browser and selector tied to runtime catalog data | PAL-25 | UI can list palettes, inspect metadata, and select active palettes without hard-coded catalogs |
| PAL-27 | blocked | Build a web editor for fixed-stop palettes with create/update/delete flows | PAL-26 | UI edits round-trip through firmware contracts and persist to active `palettes.json` |
| PAL-28 | blocked | Add generator palette editing UI and validation messaging | PAL-26, PAL-18 | UI can edit generator-backed palettes using the documented registry ids and params |
| PAL-29 | blocked | Add display-oriented palette assignment flows in the current system UI | PAL-26, PAL-27, PAL-28, PAL-20 | Users can assign palettes to the display/effect path through the same runtime catalog used by firmware |

## Phase F - Testing, Diagnostics, and Completion Gates

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PAL-30 | done | Add contract tests for palette catalog schemas and greenfield fixture expectations | PAL-03, PAL-04 | Schema drift or catalog-shape regressions fail in native test coverage |
| PAL-31 | done | Add runtime tests for generator-backed palette construction and sampling integration | PAL-18, PAL-20 | Native tests cover documented generator ids and render-path resolution |
| PAL-32 | blocked | Add adapter parity tests for palette catalog commands and queries | PAL-24, PAL-25 | Serial and REST return equivalent outcomes for shared palette operations |
| PAL-33 | todo | Add diagnostics/log events for palette load, migration, validation, and persistence failures | PAL-12, PAL-14, PAL-24 | Palette failures are observable with stable event shapes and actionable reasons |
| PAL-34 | blocked | Add a smoke flow covering boot, palette load, palette selection, render, and show | PAL-20, PAL-29, PAL-33 | Device/native smoke tests prove palette management is integrated into the display path |
| PAL-35 | blocked | Define display completion gate for palettes and close this backlog only when met | PAL-22, PAL-29, PAL-34 | Display is not considered complete until palette storage, runtime selection, and UI assignment all work end to end |

## Recommended Execution Order

1. Treat the firmware/runtime palette subsystem as complete through serial control and render-path integration.
2. Keep the remaining work focused on web adapter parity, web UI, diagnostics, and completion gates.
3. Do not reopen the storage/domain/runtime phases unless a concrete defect is found.
4. Add adapter/API parity before building browser/editor UI so the web layer talks to real runtime surfaces.
5. Close with diagnostics, a display smoke gate, and an explicit completion decision.

## Dependencies on Existing Backlog

- `P2-07` is effectively the runtime execution slice of this backlog and should be treated as complete only when `PAL-17` through `PAL-22` are done.
- `P2-09` depends on the same registry/fallback behavior defined in `PAL-21`.
- `P4-*` web work remains blocked by the current deferred web/network track and should stay blocked until that gate is lifted.

## Exit Criteria

This backlog is complete when:

- The project ships both `default-palettes.json` and mutable `palettes.json` in the documented catalog shape.
- The greenfield repo continues to assume catalog-shaped palette files only; no legacy flat-map compatibility path is required.
- A real `PaletteManager` service owns palette loading, indexing, fallback, and persistence.
- Static and generator-backed palettes resolve through a stable runtime registry.
- The render/display path can select and use palettes by stable catalog identity.
- Control adapters and the web UI can browse, edit, and assign palettes through shared contracts.
- Native and smoke coverage prove the display path works end to end with palette management enabled.
- The backlog should be treated as firmware/runtime complete today, but not fully closed until the blocked web/UI items are either delivered or explicitly removed from scope.