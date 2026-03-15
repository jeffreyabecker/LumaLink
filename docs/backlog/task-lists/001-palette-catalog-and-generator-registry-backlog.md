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

## Phase A - Registry First

Goal: make generator enumeration and parameter metadata explicit before changing catalog ownership.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALM-01 | done | Introduce immutable palette generator descriptor types and registry API | none | Code can enumerate stable generator ids and typed/defaulted parameter descriptors from one source of truth |
| PALM-02 | todo | Refactor palette runtime construction to resolve generators through the registry instead of string-branch chains | PALM-01 | Adding a generator requires one registry registration path rather than duplicated edits |
| PALM-03 | done | Move generator param validation behind registry-backed validation helpers | PALM-01 | Invalid generator ids and params are rejected without depending on opportunistic runtime construction failure |
| PALM-04 | done | Expand palette control read models to expose generator descriptors rather than ids-only metadata | PALM-01 | Control adapters can enumerate generator ids and parameter metadata needed for editing flows |
| PALM-05 | doing | Add native tests for generator descriptor enumeration, validation, and control query projection | PALM-02, PALM-03, PALM-04 | Tests cover ids, params, defaults, ranges, and rejection behavior for invalid generator payloads |

## Phase B - Catalog Owner Extraction

Goal: preserve palette catalog behavior while removing `PaletteManager` as the owner type.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALM-06 | todo | Introduce `PaletteCatalogStore` as the control-side owner of active/default palette catalogs | PALM-03 | Catalog boot, persistence, ordering, and versioning work without `PaletteManager`-specific API names |
| PALM-07 | todo | Rebind palette control services and kernel wiring from `PaletteManager` to `PaletteCatalogStore` | PALM-06 | `App`, `Kernel`, and palette CQRS handlers compile and behave without `PaletteManager` |
| PALM-08 | todo | Migrate tests from `PaletteManager` naming to catalog-store naming and seams | PALM-06, PALM-07 | Existing palette lifecycle/control tests pass with the new owner type and no `PaletteManager` includes remain in affected suites |
| PALM-09 | todo | Delete `PaletteManager` and remove remaining includes/usages across app, kernel, control, and tests | PALM-07, PALM-08 | No production or test code depends on `PaletteManager` |

## Phase C - Contract and Documentation Cleanup

Goal: leave ownership and public metadata surfaces consistent after the removal.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALM-10 | todo | Update app-state ownership docs to split mutable palette catalog state from immutable generator metadata | PALM-06 | Ownership docs name the new catalog owner and registry responsibilities accurately |
| PALM-11 | todo | Update rendering/effects docs to reference the generator registry as the metadata source of truth | PALM-02, PALM-10 | Docs no longer describe `PaletteManager` as the documented generator-id owner |
| PALM-12 | todo | Remove transitional ids-only generator fields once adapters and tests consume descriptor metadata | PALM-04, PALM-08 | Palette control contracts no longer carry redundant `supportedGeneratorIds` data |

## Sequencing Notes

- Do the registry extraction first. Removing `PaletteManager` before generator metadata has a real owner would just relocate the same hard-coded list.
- Keep the current palette catalog query usable during Phase A, but treat ids-only generator metadata as transitional.
- Prefer a dedicated generator metadata query or an expanded descriptor payload over adding more implicit rules to palette config validation.
- Treat runtime palette construction as render-owned code and generator metadata as immutable shared program-text state.

## Immediate Start Slice

Start with:

1. `PALM-02` refactor runtime palette construction to resolve generators through the registry instead of string-branch chains.
2. `PALM-05` finish locking the metadata seam down with native tests around the refactored runtime path.
3. `PALM-06` begin extracting the palette catalog owner once the runtime registry path is unified.