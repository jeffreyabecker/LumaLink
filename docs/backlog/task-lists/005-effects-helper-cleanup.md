# PicoLED Effects Helper Cleanup Backlog

Purpose: reduce copy-paste maintenance in the shared render helper layer by splitting `EffectsHelper` into clearer domains, pruning dead or redundant surface area, and replacing repetitive parsing and parameter-binding boilerplate with disciplined table-driven macros where they improve clarity.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Intent

This backlog is narrower than the broader effects implementation work and should stay focused on one problem:

- `EffectsHelper` currently mixes parameter ids, string vocab, enum parsing, timing math, palette/background sampling, and settings binding in one umbrella header,
- several helper surfaces are public only because they live in the umbrella header rather than because they are meaningful standalone APIs,
- repetitive constant declarations, parser ladders, and `applySettingsFromParameters(...)` branches increase maintenance cost and make additions error-prone,
- include consumers currently pull a kitchen-sink helper even when they only need one small domain such as timing math or palette sampling.

This backlog does not introduce new effects or new public control-plane contracts. It restructures the helper layer so existing behavior is easier to maintain and audit.

## Current Audit Summary

The current helper layer has these issues:

- `EffectsHelper` acts as a kitchen-sink compatibility header rather than a coherent domain boundary,
- parameter id declarations are repetitive and manually duplicated,
- enum string vocabularies and parser functions are repetitive and manually duplicated,
- `applySettingsFromParameters(...)` contains a long mechanical branch ladder that is difficult to audit and extend,
- some helpers are public only as incidental exposure from the umbrella header,
- at least one overload and one wrapper appear removable without behavior change.

The current audit also found useful constraints:

- most helper logic is live and should not be aggressively deleted,
- all current parameter-binding branches have real in-tree consumers,
- the main cleanup win is surface shaping and boilerplate reduction, not broad behavioral rewrites.

## Target Outcome

The completed helper cleanup should have these properties:

- the umbrella helper remains available as a compatibility shim,
- helper code is split into logical domains with narrower includes,
- repetitive parameter-id and enum-vocabulary declarations come from one source of truth,
- parser and parameter-binding logic are easier to extend without copy-paste,
- dead or redundant wrapper surface is removed,
- behavior remains unchanged for first-party effects and overlays.

## Scope Summary

In scope:

- splitting `EffectsHelper` into internal logical headers while keeping a shim include,
- introducing narrowly scoped X-macro or table-driven macro lists for repetitive declarations,
- removing dead or redundant helper surface proven unused in-tree,
- demoting implementation-only helper functions out of the umbrella surface where practical,
- updating first-party helper consumers to include narrower domains when appropriate,
- adding or adjusting tests if required to lock in unchanged behavior during refactor.

Out of scope:

- new effect families,
- changes to user-facing effect semantics,
- broad renaming of stable public parameter ids,
- UI implementation work,
- speculative generic abstractions beyond the concrete duplication already present.

## Design Direction

- Keep `EffectsHelper` as a compatibility shim.
- Split internals by domain rather than by effect.
- Use macros only for repetitive data-definition patterns, not for arithmetic or business logic.
- Prefer one source of truth for parameter ids and enum string vocabularies.
- Treat parser and parameter-binding helpers as implementation-facing domains unless a broader API need is proven.
- Preserve existing behavior and naming unless there is a clear dead-surface removal with low compatibility risk.

## Non-Goals

- Do not turn the helper layer into heavy macro metaprogramming.
- Do not refactor unrelated effects just because they include the shim today.
- Do not remove live parameter-binding branches without proven non-use.
- Do not mix this cleanup with effect feature work or rendering contract changes.
- Do not widen `EffectsHelper` with new generic utility code during the cleanup.

## Phase A - Audit And Bound The Surface

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EHC-01 | todo | Inventory all exported `EffectsHelper` constants, functions, classes, and templates by consumer | none | The backlog or companion note lists which symbols are externally consumed, internally consumed, redundant, or dead |
| EHC-02 | todo | Confirm dead or redundant surfaces with in-tree usage evidence | EHC-01 | Known candidates such as redundant wrappers or unused overloads are verified against workspace usage before any removal |
| EHC-03 | todo | Define the target logical domains for the helper split | EHC-01 | The refactor has an agreed domain map such as ids, vocab/parsing, timing math, samplers, and settings/render glue |
| EHC-04 | todo | Decide which symbols remain in the shim surface versus move to implementation-only domains | EHC-02, EHC-03 | The intended post-split umbrella surface is explicitly scoped rather than inherited accidentally |

Phase A notes:

- The point of this phase is to make the cleanup evidence-driven rather than aesthetic.
- Prefer concrete usage proof over assumptions about what “looks unused”.

## Phase B - Introduce Domain Headers Behind The Shim

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EHC-05 | todo | Create internal helper domains behind the existing `EffectsHelper` shim | EHC-03, EHC-04 | The umbrella header becomes a compatibility include over smaller logical helper headers |
| EHC-06 | todo | Move timing and unit-interval helpers into a dedicated timing/math domain | EHC-05 | Timing helpers can be included independently of parameter parsing and sampler code |
| EHC-07 | todo | Move palette/background sampler helpers into a dedicated sampling domain | EHC-05 | Pixel and background sampler logic is isolated from timing and settings-binding code |
| EHC-08 | todo | Move parameter ids, enum vocab, and parser helpers into dedicated parameter domains | EHC-05 | Parameter-name and string-vocabulary logic no longer lives interleaved with math and sampling logic |

Implementation note:

- Keep the namespace stable while the internals move.
- Preserve include compatibility first; narrow includes afterward where there is clear value.

## Phase C - Replace Mechanical Boilerplate With Table-Driven Definitions

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EHC-09 | todo | Convert repetitive parameter-id declarations to a single table-driven source | EHC-08 | Parameter id constants are generated from one maintained list rather than hand-expanded declarations |
| EHC-10 | todo | Convert enum string vocabularies and parsers to table-driven definitions | EHC-08, EHC-09 | Background, waveform, wrap, blend, and travel vocab stay behaviorally identical but are defined from one source of truth per enum |
| EHC-11 | todo | Refactor `applySettingsFromParameters(...)` into macro-assisted field families | EHC-09, EHC-10 | Repetitive binding branches are collapsed into a small number of disciplined patterns such as milliseconds, unit-u16, bool, and enum parsing |
| EHC-12 | todo | Keep non-repetitive arithmetic and sampler logic as normal C++ | EHC-10, EHC-11 | Macro use is limited to declarative repetition and does not obscure actual helper logic |

Implementation note:

- Prefer X-macro lists or similarly simple table patterns.
- `#undef` temporary helper macros after use.

## Phase D - Remove Proven Redundant Surface

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EHC-13 | todo | Remove the redundant `fillSettingsFromParameters(...)` wrapper after migrating its in-tree caller | EHC-02, EHC-11 | No in-tree code still depends on the wrapper and `applySettingsFromParameters(...)` remains the single settings-binding entry point |
| EHC-14 | todo | Remove the unused float overload of `computePalettePhaseIndex(...)` if no compatibility need remains | EHC-02, EHC-06 | The dead overload is dropped without changing live effect behavior |
| EHC-15 | todo | Demote implementation-only parser and binding helpers out of the umbrella surface where practical | EHC-08, EHC-11, EHC-13, EHC-14 | Helpers that are only binding internals no longer appear as broad public surface by default |
| EHC-16 | todo | Audit include consumers for narrower domain includes where the change is low-risk | EHC-05, EHC-15 | Clear single-domain consumers stop including the full umbrella helper when a narrower include is sufficient |

Phase D notes:

- Do not remove any `applySettingsFromParameters(...)` branch unless usage evidence shows it is truly dead.
- Prefer deleting only proven redundant or dead surface.

## Phase E - Regression Coverage And Documentation Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EHC-17 | todo | Add or update native tests to lock in unchanged helper behavior during the refactor | EHC-11, EHC-13, EHC-14 | Refactor-safe coverage exists for parsing, timing helpers, and representative parameter binding |
| EHC-18 | todo | Add tests or assertions for representative enum parsing and parameter-binding families | EHC-10, EHC-11 | Table-driven definitions are protected against accidental omissions or mis-mapped values |
| EHC-19 | todo | Update code-facing docs or backlog notes to describe the new helper layout and shim intent | EHC-05, EHC-16 | Future work can find the correct helper domain without reopening the audit |
| EHC-20 | todo | Re-audit the final helper surface for dead exports and duplicated local logic | EHC-17, EHC-18, EHC-19 | The refactor closes with a final pass proving the split reduced boilerplate and did not leave new accidental surface behind |

Phase E note:

- The final audit should explicitly revisit any local duplication that remains in first-party effects after the helper split.

## Suggested Ticket Slices

### EHC-T1 Surface Audit And Domain Map

- Story: turn the one-file helper into an explicitly scoped set of domains without changing behavior.
- Depends on: EHC-01, EHC-02, EHC-03, EHC-04.
- DoD:
  - exported helper surface is inventoried,
  - dead and redundant candidates are evidence-backed,
  - target domain boundaries are written down before code motion starts.

### EHC-T2 Shim Split And Include Narrowing

- Story: split the helper into logical headers while preserving the umbrella include for compatibility.
- Depends on: EHC-05, EHC-06, EHC-07, EHC-08, EHC-16.
- DoD:
  - the shim header remains valid,
  - internal domains are separated cleanly,
  - obvious single-domain consumers can adopt narrower includes without churn.

### EHC-T3 Table-Driven Parameter And Enum Cleanup

- Story: remove the mechanical repetition in parameter ids, enum vocabularies, parsers, and settings binding.
- Depends on: EHC-09, EHC-10, EHC-11, EHC-12.
- DoD:
  - one source of truth exists for each repetitive vocabulary,
  - parser and binding logic are shorter and easier to audit,
  - macro use stays narrow and disciplined.

### EHC-T4 Dead-Surface Removal And Final Audit

- Story: delete the proven redundant wrapper and dead overload, then close with a surface audit.
- Depends on: EHC-13, EHC-14, EHC-15, EHC-17, EHC-20.
- DoD:
  - redundant helper entry points are removed,
  - behavior remains unchanged,
  - the final helper surface is intentionally shaped rather than historically accumulated.

## Completion Gate

This backlog is complete when all of the following are true:

- `EffectsHelper` remains available as a compatibility shim,
- helper logic is split into coherent internal domains,
- repetitive parameter and enum boilerplate comes from one source of truth,
- proven dead or redundant surface has been removed,
- live parameter-binding paths remain intact,
- first-party helper consumers can include narrower domains where that improves clarity without compatibility churn.