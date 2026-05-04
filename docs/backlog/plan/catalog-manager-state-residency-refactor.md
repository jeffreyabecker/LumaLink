# CatalogManager State Residency Refactor Backlog

Purpose: define the implementation work to reduce long-lived RAM retained by `CatalogManager` by replacing heavyweight always-live effect and palette registration records with compact resident indexes, compile-time or startup-owned descriptors, and on-demand loading for stopped-palette details and runtime materialization.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `modules/effects_core/firmware/CatalogManager.h`
- `modules/effects_core/firmware/CatalogManager.cpp`
- `modules/effects_core/firmware/CatalogTypes.h`
- `modules/effects_core/firmware/CatalogSpecs.h`
- `modules/effects_core/firmware/EffectsCoreRegistrations.cpp`
- `modules/fire/firmware/FireModule.cpp`
- `modules/effects_core/firmware/api/CatalogController.cpp`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/14-palette-catalog-and-storage.md`
- `docs/vision-plan/02-coding-guidelines.md`

## Current State

- `CatalogManager` currently owns two long-lived resident collections:
  - `std::vector<EffectRegistration> registrations_`
  - `mutable std::vector<PaletteRegistration> registeredPaletteEntries_`
- `EffectRegistration` is relatively heavy for a startup registry entry because each record owns multiple strings plus three callable seams:
  - `getJsonSchema`
  - `validateParameters`
  - `factory`
- `PaletteRegistration` is also heavy because generator-backed palette entries retain:
  - strings
  - a `JsonDocument` schema
  - a validation callback
  - a runtime factory
- Stopped-palette entries are currently materialized into full `PaletteRegistration` records at load time.
- Each stopped-palette record currently duplicates the stop payload in RAM because:
  - `stops` remains stored on the registration
  - `makeStoppedPaletteRegistration(...)` also captures the stop string inside a factory lambda
- `ensureStoppedPalettesLoaded()` lazily scans persisted palette documents only once, but once loaded those full registration records remain resident for the process lifetime.
- Adapter-facing APIs currently expose heavyweight catalog records directly:
  - `effects()` returns a span of `EffectRegistration`
  - `palettes()` returns a copied vector of `PaletteRegistration`
  - `CatalogController` serializes those records directly into API responses
- Runtime palette creation and query access therefore share the same resident representation even though their needs are different.

## Problem Statement

The current `CatalogManager` design keeps more effect and palette metadata resident in RAM than the device needs during steady-state operation.

That creates several issues:

- the resident cost of built-in and module-contributed catalog entries is higher than necessary because full registration records remain alive after startup
- stopped palettes keep both summary metadata and full stop payload materialization resident even when most requests only need list data
- runtime creation concerns and adapter query concerns are coupled to the same heavy in-memory record shape
- HTTP list endpoints force the manager to keep schema-bearing and callable-bearing registration records convenient to copy rather than minimal to retain
- future module growth will continue increasing steady-state RAM because new registrations append additional strings, lambdas, and schemas to those resident vectors

## Implementation Goal

Land a `CatalogManager` design with these properties:

- built-in and module-contributed effect and generator-palette registrations remain startup-owned contributions
- long-lived resident catalog data becomes compact and summary-oriented
- stopped-palette library details load on demand instead of staying fully materialized in RAM
- runtime palette and effect creation continue to work through `CatalogManager`
- adapter-facing queries consume explicit summary or detail seams instead of raw heavyweight registration containers
- schema generation and validation seams remain available where needed, but do not force full resident per-entry `JsonDocument` storage unless required
- homepage curation remains manager-owned and document-backed

## Scope Guardrails

- Keep `CatalogManager` as the authoritative owner for effect catalog queries, generator-palette registrations, stopped-palette library persistence, homepage palette curation, and runtime palette materialization.
- Do not move palette runtime resolution into render-side code.
- Do not fold stopped-palette persistence into `ConfigurationManager` helper abstractions or any preset-store replacement.
- Keep persistence as manager-owned document reads and writes with owner-local codecs.
- Preserve module-contributed startup registration semantics.
- Avoid frontend implementation work in this task.
- Prefer an incremental refactor that introduces additive query seams before removing compatibility accessors.

## Key Design Shift

The main correction is to stop using one heavyweight `EffectRegistration` or `PaletteRegistration` shape as all of these things at once:

- startup contribution contract
- resident in-memory catalog record
- adapter response model
- runtime materialization descriptor

The intended split is:

- startup contributors publish rich descriptors or factories once
- `CatalogManager` retains compact resident summaries and lightweight lookup handles
- full stopped-palette documents load on demand for detail fetches and runtime palette creation
- API adapters serialize explicit query DTOs rather than copying full internal registration records

## Target Architecture

### Runtime ownership

- `CatalogManager` owns:
  - a compact effect summary index
  - a compact generator-palette summary index
  - a compact stopped-palette summary index
  - homepage palette curation persistence
  - runtime materialization lookup for effects and palettes
- Stopped-palette documents remain persisted under the palette library root and are loaded only when needed.
- Module startup code remains responsible for registering built-in and module-owned effect or generator-palette contributions.

### Resident state model

- Replace resident `EffectRegistration` storage with lightweight effect index entries containing only what must remain resident for common reads and creation lookup.
- Replace resident full `PaletteRegistration` storage with lightweight palette summary entries containing only:
  - kind
  - id
  - display name
  - eligibility flags or source family if needed
- Do not retain stopped-palette stop strings, schema documents, or factory closures in the resident summary index.
- Do not duplicate stop strings in RAM through both stored record fields and lambda captures.

### Runtime creation model

- Keep `CatalogManager::createEffect(...)` and `CatalogManager::createPalette(...)` as the public runtime materialization seams.
- For effects and generator palettes:
  - keep a lightweight creation lookup that can instantiate the runtime object without requiring full adapter-facing registration records to remain resident
- For stopped palettes:
  - read the persisted record by id on demand
  - parse the stop string only for that request
  - return the runtime palette
- Keep fallback-palette behavior stable when lookup fails.

### Query model

- Add explicit manager-owned query methods for:
  - listing effect summaries
  - listing palette summaries
  - finding one palette summary by id
  - loading one stopped-palette detail record on demand
  - listing homepage palette ids
- Long-term end state: adapters should stop serializing raw `EffectRegistration` and `PaletteRegistration` records directly.

### Persistence shape

- Keep persisted stopped-palette documents and homepage curation documents unchanged in the first pass.
- Preserve one-document-per-stopped-palette storage under `palettes/<palette-id>`.
- Preserve the separate homepage curation document.
- Defer any schema or document-shape changes unless the resident-state refactor proves they are necessary.

## Task List

### 1. Update ownership and palette-storage docs

- Status: `todo`
- Update `docs/usage/app-state-ownership.md` so the `CatalogManager` inventory describes compact resident summaries plus on-demand stopped-palette document reads rather than implying full library-record materialization in RAM.
- Update `docs/vision-plan/14-palette-catalog-and-storage.md` to match the actual implementation target.
- Correct any wording that still implies a `begin()`-time stopped-palette hydration model if the code continues using lazy first access instead.
- Remove stale preset-store references while touching the docs.

### 2. Define compact effect and palette summary types

- Status: `todo`
- Add explicit lightweight summary types for:
  - effect catalog entries
  - palette catalog entries
  - optional palette detail records if separate from summary
- Keep those types near the catalog domain rather than embedding anonymous structural drift inside controllers.
- Ensure the compact resident types do not contain `JsonDocument` fields or duplicated stop strings unless a concrete call path requires them.

### 3. Separate startup contribution descriptors from resident catalog entries

- Status: `todo`
- Refactor the startup registration seams so rich contribution-time data does not become the default long-lived resident record.
- Allow startup contributors to provide:
  - effect identity and display metadata
  - stage kind or source family metadata
  - creation hooks
  - schema or validation hooks as needed
- Convert those rich descriptors into smaller resident lookup entries after registration.

### 4. Replace resident effect registrations_ with a compact lookup structure

- Status: `todo`
- Remove the long-term dependence on `std::vector<EffectRegistration> registrations_` as the primary resident effect catalog store.
- Preserve lookup by effect id and effect creation behavior.
- Ensure list and detail APIs can still expose the necessary effect metadata without forcing full registration objects to remain resident.
- Consider whether effect schema generation should become on-demand rather than forcing a stored `JsonDocument` or heavy adapter copy path.

### 5. Replace registeredPaletteEntries_ with compact summary storage

- Status: `todo`
- Remove the long-term dependence on `std::vector<PaletteRegistration> registeredPaletteEntries_` as the primary resident palette store.
- Keep generator-backed entries as lightweight startup-owned or compile-time-backed summary-plus-lookup records.
- Keep stopped-palette resident entries as summaries only.
- Eliminate the current duplicated stop-string retention for stopped palettes.

### 6. Make stopped-palette detail loads explicit and on-demand

- Status: `todo`
- Add helper methods to load one stopped-palette record by id from persistence when required.
- Use those helpers for:
  - stopped-palette detail queries
  - runtime palette materialization from a stopped-palette id
  - stopped-palette update validation where the existing persisted value must be compared
- Keep list queries summary-only.

### 7. Add explicit query seams on CatalogManager

- Status: `todo`
- Add explicit methods for:
  - listing effect summaries
  - listing palette summaries
  - finding a palette by id as summary or detail as appropriate
  - loading homepage palette ids
- Keep the first pass additive so `CatalogController` can migrate before compatibility accessors are removed.
- Avoid returning raw internal resident containers as the long-term public surface.

### 8. Migrate CatalogController to summary or detail DTOs

- Status: `todo`
- Refactor `CatalogController` so it no longer serializes raw `EffectRegistration` or `PaletteRegistration` records copied directly from the manager.
- Keep current external API behavior where practical in phase one.
- If response DTO splits are required, keep them manager-owned and codec-local rather than ad hoc in the controller.

### 9. Preserve generator-palette and effect creation behavior while shrinking resident state

- Status: `todo`
- Ensure `createEffect(...)` continues to resolve built-in and module-contributed effect instances by stable effect id.
- Ensure `createPalette(...)` continues to support:
  - inline stop strings
  - generator ids
  - stopped-palette ids
  - fallback palette behavior on missing lookup
- Keep runtime creation logic centralized in `CatalogManager`.

### 10. Rework stopped-palette mutation paths around summary-plus-detail ownership

- Status: `todo`
- Refactor `upsertPalette()`, `removePalette()`, `setHomepagePaletteIds()`, and `normalizeHomepagePaletteIds()` so they depend on compact resident summaries plus targeted detail loads instead of full resident `PaletteRegistration` materialization.
- Preserve homepage-cascade behavior when removing a stopped palette.
- Keep generator-backed registrations immutable from stopped-palette CRUD paths.

### 11. Decide whether effect schemas become on-demand in phase one

- Status: `todo`
- Make an explicit phase-one decision on effect schema residency.
- Recommended first pass:
  - keep callable schema-generation hooks available
  - generate schema documents only when an adapter or caller actually needs them
  - do not persist prebuilt per-effect `JsonDocument` schemas in long-lived resident catalog entries
- If some current API paths still need full schema documents per effect, introduce a dedicated detail seam rather than putting schemas back into summary entries.

### 12. Add focused tests for summary, detail, and runtime materialization behavior

- Status: `todo`
- Add tests that confirm:
  - effect summary queries remain stable
  - palette summary queries do not require full stopped-palette detail materialization
  - stopped-palette detail loads work on demand
  - runtime palette creation still resolves generator ids and stopped-palette ids correctly
  - homepage curation still prunes missing palette ids
  - module-contributed generator registrations remain immutable through stopped-palette CRUD
- Prefer behavior-focused tests over approximate RAM assertions.

### 13. Remove compatibility surfaces after adapter migration

- Status: `todo`
- Remove or deprecate `effects()` and `palettes()` in their current heavyweight forms once adapters no longer depend on them.
- Keep the public manager surface centered on explicit summary, detail, mutation, and runtime-materialization seams.

## Suggested Delivery Order

1. Update ownership and palette-storage docs.
2. Define compact summary and detail types.
3. Add additive query seams to `CatalogManager`.
4. Migrate `CatalogController` to those seams.
5. Replace resident effect and palette record storage with compact lookup structures.
6. Rework stopped-palette mutation paths around on-demand detail loads.
7. Remove compatibility accessors after tests land.

## Open Questions

- What effect metadata must remain available to adapters in phase one beyond id, display name, stage kind, description, tags, and source module?
- Should effect schema retrieval become a dedicated detail API or remain bundled with the current effect catalog response in phase one?
- Does any current render or control path require full stopped-palette detail access outside of palette materialization and stopped-palette CRUD?
- Should generator-palette summaries expose a flag that distinguishes built-in versus module-contributed entries for adapter use, or is kind plus stable id sufficient?

## Non-Goals For This Backlog

- Refactoring `RenderingManager` in the same change.
- Reworking render-side palette application inside `RenderPipeline`.
- Changing the stopped-palette persisted document format in phase one.
- Introducing browser-side cache redesign work.
- Reworking output-type registration inherited from `DefaultRenderingResourcesProvider` unless a concrete dependency is discovered during implementation.