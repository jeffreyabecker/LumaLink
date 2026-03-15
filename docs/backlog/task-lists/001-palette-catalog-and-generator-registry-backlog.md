# PicoLED Palette Catalog and Generator Registry Backlog

Purpose: remove `PaletteManager` by splitting mutable palette catalog ownership from immutable generator metadata and runtime palette construction.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Scope

This backlog owns:

- removal of `PaletteManager` from the app and kernel graph,
- introduction of a control-side palette catalog owner for persisted palette definitions,
- introduction of a shared generator registry that can enumerate generator ids and parameter metadata,
- migration of validation and palette control read models away from hard-coded generator lists,
- tests and docs needed to preserve serial-friendly metadata and render/runtime behavior during the split.

This backlog does not own:

- web UI implementation for palette browsing or editing,
- unrelated effect catalog work,
- render queue or configured-vs-applied render-state reconciliation beyond the palette seams directly affected by this split.

## Current Status Snapshot

- Phase A is complete in code and tests.
- Runtime palette construction is registry-owned via `PaletteGeneratorRegistry`, not `PaletteManager` string branching.
- Generator descriptors now drive palette validation and palette control metadata.
- Palette animation cadence has been moved out of runtime palette wrappers and into effect-owned `palette_step` settings.
- The old `SteppedPalette` wrapper and legacy rainbow/temporal-rainbow `updateStep` compatibility path have been removed.
- Phase B is complete in code and tests: `PaletteCatalogStore` is now the active control-side catalog owner wired through `App`, `Kernel`, palette CQRS services, and the affected tests.
- Phase C is complete in code and source-of-truth docs: ownership and rendering docs now name `PaletteCatalogStore` and `PaletteGeneratorRegistry`, and the redundant ids-only generator field has been removed from palette control payloads.

## Phase A - Registry First

Goal: make generator enumeration and parameter metadata explicit before changing catalog ownership.

Status: complete. The registry owns runtime construction, descriptor enumeration, validation, and control projection. The old palette-side step wrapper path has been removed and effect-side `palette_step` now owns cadence.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALM-01 | done | Introduce immutable palette generator descriptor types and registry API | none | Code can enumerate stable generator ids and typed/defaulted parameter descriptors from one source of truth |
| PALM-02 | done | Refactor palette runtime construction to resolve generators through the registry instead of string-branch chains | PALM-01 | Adding a generator requires one registry registration path rather than duplicated edits |
| PALM-03 | done | Move generator param validation behind registry-backed validation helpers | PALM-01 | Invalid generator ids and params are rejected without depending on opportunistic runtime construction failure |
| PALM-04 | done | Expand palette control read models to expose generator descriptors rather than ids-only metadata | PALM-01 | Control adapters can enumerate generator ids and parameter metadata needed for editing flows |
| PALM-05 | done | Add native tests for generator descriptor enumeration, validation, and control query projection | PALM-02, PALM-03, PALM-04 | Tests cover ids, params, defaults, ranges, and rejection behavior for invalid generator payloads |

## Phase B - Catalog Owner Extraction

Goal: preserve palette catalog behavior while removing `PaletteManager` as the owner type.

Status: complete. `PaletteCatalogStore` now owns active/default palette catalog boot, persistence, ordering, and versioning, and the app/kernel/control/test graph no longer depends on `PaletteManager`.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALM-06 | done | Introduce `PaletteCatalogStore` as the control-side owner of active/default palette catalogs | PALM-03 | Catalog boot, persistence, ordering, and versioning work without `PaletteManager`-specific API names |
| PALM-07 | done | Rebind palette control services and kernel wiring from `PaletteManager` to `PaletteCatalogStore` | PALM-06 | `App`, `Kernel`, and palette CQRS handlers compile and behave without `PaletteManager` |
| PALM-08 | done | Migrate tests from `PaletteManager` naming to catalog-store naming and seams | PALM-06, PALM-07 | Existing palette lifecycle/control tests pass with the new owner type and no `PaletteManager` includes remain in affected suites |
| PALM-09 | done | Delete `PaletteManager` and remove remaining includes/usages across app, kernel, control, and tests | PALM-07, PALM-08 | No production or test code depends on `PaletteManager` |

## Phase C - Contract and Documentation Cleanup

Goal: leave ownership and public metadata surfaces consistent after the removal.

Status: complete. Ownership docs, rendering docs, and palette control payloads now align with the registry-first/catalog-store model.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALM-10 | done | Update app-state ownership docs to split mutable palette catalog state from immutable generator metadata | PALM-06 | Ownership docs name the new catalog owner and registry responsibilities accurately |
| PALM-11 | done | Update rendering/effects docs to reference the generator registry as the metadata source of truth | PALM-02, PALM-10 | Docs no longer describe `PaletteManager` as the documented generator-id owner |
| PALM-12 | done | Remove transitional ids-only generator fields once adapters and tests consume descriptor metadata | PALM-04, PALM-08 | Palette control contracts no longer carry redundant `supportedGeneratorIds` data |

## Sequencing Notes

- Do the registry extraction first. Removing `PaletteManager` before generator metadata has a real owner would just relocate the same hard-coded list.
- Keep the current palette catalog query usable during Phase A, but treat ids-only generator metadata as transitional.
- Prefer a dedicated generator metadata query or an expanded descriptor payload over adding more implicit rules to palette config validation.
- Treat runtime palette construction as render-owned code and generator metadata as immutable shared program-text state.
- The next real dependency break is introducing the replacement catalog owner before touching app/kernel/control wiring. The registry work is already done.

## Completion Note

This backlog slice is complete:

1. Generator metadata and validation are registry-owned.
2. `PaletteCatalogStore` is the control-side owner for palette catalog persistence and versioning.
3. Palette control payloads expose generator descriptors without a redundant ids-only field.