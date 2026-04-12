# Fire Chroma And Brightness Overlay Backlog

Purpose: define and sequence the work needed to split fire rendering into an RGB-first fire chroma source plus reusable brightness overlays, while preserving the small amount of pre-RGB hotspot coupling needed for convincing white-hot fire behavior.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: partially implemented.

The repo now has a concrete fire split under `src/modules/fire/`:

- `FireHeatFieldPalette` is implemented as a real LumaWave palette and registered as `effects.fire.chroma-palette`
- `FireBrightnessOverlay` is implemented as a separate filter overlay and registered as `effects.fire.brightness-overlay`
- the fire chroma palette now uses descriptive controls such as `palette_resolution`, `cooling_bias`, `flare_intensity`, `phase_rate`, and `hotspot_threshold`
- hotspot metadata is encoded into the full 16-bit `C` channel as a fire-local sideband payload
- the overlay can consume encoded hotspot metadata or fall back to a derived warm-brightness heuristic when encoded metadata is absent
- focused native coverage exists in `test_a4_fire_chroma_palette`, and adjacent lifecycle/module-catalog tests were updated and validated against the current runtime seams

What is still open is mostly the documentation and control-surface follow-through: the design docs have not yet been rewritten to make this backlog's split the canonical spec, and the backlog does not yet have contract examples or read-model documentation for source-plus-overlay assignment.

## Design Intent

This backlog captures the design direction established by the recent fire-plan review:

- the underlying render buffer is fundamentally RGB, not HSB
- HSB is still valid as internal generator math, but not as the runtime composition model
- brightness-domain behavior should move toward overlays where possible
- fire-specific chroma behavior should remain in a source-side fire model
- the hottest regions still need a narrow pre-RGB coupling seam so saturation can collapse toward yellow-white rather than only becoming brighter orange

The target decomposition is:

- fire chroma source: owns ember-to-flame color simulation
- brightness overlays: own flicker, attenuation, and intensity modulation over rendered RGB pixels
- hotspot coupling seam: lets the fire source react to peak heat or flare state before RGB is finalized

## Scope

- Fire-oriented palette and source-generation architecture
- Brightness-domain overlays that can be reused by warm-flicker families
- Control and metadata surfaces needed to expose the split cleanly
- Test coverage proving the split works at render and contract boundaries

## Non-Goals

- Do not implement a physically accurate combustion model
- Do not convert all warm effects into one monolithic fire engine
- Do not force every fire look to use the same source strategy
- Do not move hue or saturation decisions into post-RGB overlays
- Do not add shipped preset catalogs as part of the initial split

## Architectural Rules

- Treat RGB pixels as the render-composition truth.
- Treat HSB or heat math as internal source-side authoring logic only.
- Move pure intensity modulation into overlays when it can be expressed as post-color scaling, attenuation, or masking.
- Keep hue progression and peak desaturation in the source-side fire chroma model.
- Allow the source to consume one narrow hotspot or heat signal so white-core behavior remains possible.

## Work Phases

## Phase 1 - Canonical Design Split

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| FIRE-01 | doing | Rewrite the fire palette generator spec as a fire chroma source spec instead of a fully brightness-coupled generator | A4 | none | The canonical fire spec clearly separates chroma responsibilities from brightness responsibilities and treats RGB as the final composition domain |
| FIRE-02 | done | Define the hotspot coupling seam that remains inside the fire source | A4 | FIRE-01 | The spec identifies the minimum pre-RGB scalar inputs needed for hue progression and white-core desaturation |
| FIRE-03 | todo | Align the consolidated fire scalar driver plan with the chroma-source split | A4 | FIRE-01 | The fire scalar driver document describes how source signals feed both brightness overlays and source-side hotspot coupling |
| FIRE-04 | doing | Document explicit criteria for deciding whether a behavior belongs in a source or an overlay | A4, A7 | FIRE-01 | The backlog and design docs provide stable placement rules for future fire and warm-flicker work |

## Phase 2 - Brightness Overlay Model

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| FIRE-05 | todo | Define a canonical brightness-overlay vocabulary for fire and warm-flicker families | A4, A6 | FIRE-03 | Shared parameters such as flicker depth, ember floor, attenuation, turbulence gain, and response shaping have one stable naming scheme |
| FIRE-06 | todo | Audit existing intensity overlays against the new brightness-overlay role | A4 | FIRE-05 | `IntensityInTimeOverlay`, `IntensityInSpaceOverlay`, and `FlickerOverlay` have documented fit, gaps, and follow-on refactors |
| FIRE-07 | todo | Define how brightness overlays compose when multiple overlays are active | A4 | FIRE-05 | Overlay ordering and multiply/add/clamp expectations are documented and testable |
| FIRE-08 | todo | Define whether brightness overlays operate on RGB directly, luminance proxies, or both | A4 | FIRE-05 | The design states the canonical post-color intensity model and any allowed exceptions |

## Phase 3 - Fire Source And Overlay Responsibilities

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| FIRE-09 | done | Reduce the fire source parameter surface to chroma and hotspot concerns only | A4, A6 | FIRE-01, FIRE-02, FIRE-05 | Fire-source parameters no longer include pure brightness modulation controls that are better owned by overlays |
| FIRE-10 | todo | Define the reusable brightness-overlay parameter surface for warm-flicker family reuse | A4, A6 | FIRE-05 | Candle, torch, ember, and fire-adjacent families can share the same brightness-driver vocabulary |
| FIRE-11 | done | Document the minimal shared signal contract between fire sources and brightness overlays | A4, A2 | FIRE-02, FIRE-08, FIRE-09 | The design states what scalar state, if any, is shared between source-side hotspot logic and overlay-side brightness logic |
| FIRE-12 | todo | Identify which existing warm-family backlog items should depend on the new split | A4, A6 | FIRE-10 | Related task lists reference this backlog instead of reintroducing coupled brightness-and-color fire models |

## Phase 4 - Control, Metadata, And Query Surfaces

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| FIRE-13 | done | Define metadata surfaces for fire sources and brightness overlays as separate selectable concepts | A6, A2 | FIRE-09, FIRE-10 | Control/query contracts can present source-specific and overlay-specific parameters without conflating them |
| FIRE-14 | todo | Define contract examples for assigning a fire chroma source plus one or more brightness overlays | A6, A2 | FIRE-13 | Serial/web control examples show the split clearly and match the intended configured render state shape |
| FIRE-15 | todo | Define query/read-model expectations for applied fire source versus applied overlays | A6, A2 | FIRE-13 | Read models can distinguish chroma-source assignment from post-color overlay assignment |

## Phase 5 - Render And Runtime Implementation Follow-On

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| FIRE-16 | done | Refactor or replace the fire generator implementation seam to emit chroma-first output | A4 | FIRE-01, FIRE-09 | Fire rendering logic can produce color structure without owning general brightness animation |
| FIRE-17 | done | Adapt brightness-related fire modulation into overlay implementations or overlay-compatible helpers | A4 | FIRE-06, FIRE-10 | Brightness-only fire behaviors no longer require effect-local color math |
| FIRE-18 | doing | Add render-pipeline tests covering source-plus-overlay fire composition | A4, A9 | FIRE-16, FIRE-17 | Native tests prove that color and brightness split cleanly and remain deterministic |
| FIRE-19 | todo | Add control-contract tests covering assignment and metadata for the split model | A6, A9 | FIRE-13, FIRE-14, FIRE-15 | Contract tests verify that fire sources and brightness overlays are independently discoverable and assignable |

## Phase 6 - Validation And Cleanup

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| FIRE-20 | todo | Review existing fire and warm-flicker specs for duplicated brightness logic | A4 | FIRE-03, FIRE-10 | Duplicated brightness-domain rules are removed or redirected to this backlog's overlay model |
| FIRE-21 | todo | Mark superseded fire-plan sections and link them to the canonical split model | A4 | FIRE-20 | Older fire design notes no longer describe competing composition models |
| FIRE-22 | todo | Define exit criteria for considering the fire chroma versus brightness split complete | A4, A9 | FIRE-18, FIRE-19, FIRE-21 | The backlog states the documentation, metadata, runtime, and test conditions that must all be satisfied |

## Sequencing Notes

- Start with the design split and placement rules before changing runtime seams.
- Do not move white-core or peak-desaturation behavior into overlays.
- Prefer reusing and tightening the existing overlay family before adding new fire-specific overlay types.
- Keep parameter naming aligned with the effects backlog rather than inventing fire-only brightness vocabulary when a shared term already exists.
- Treat this backlog as the source of truth for future “fire source vs overlay” decisions.

## Verified Progress

- `src/modules/fire/FireHeatFieldPalette.h` implements the fire chroma source as a real heat-field palette rather than a source effect shim
- `src/modules/fire/FireBrightnessOverlay.h` implements the first fire-specific brightness overlay
- `src/modules/fire/FireHotspotCodec.h` defines the encoded-hotspot contract and derived fallback path
- `src/modules/fire/FireModule.h` and `src/modules/fire/FireModule.cpp` register the palette and overlay in one `effects.fire` module
- `test/test_a4_fire_chroma_palette/test_main.cpp` validates encoded hotspot stops, time variance, metadata scrubbing, and derived fallback
- `test/test_a1_kernel_lifecycle/test_main.cpp` and `test/test_a7_module_catalog/test_main.cpp` were updated to reflect the additional built-in fire palette and module
- validated with the native targeted test lane for `test_a4_fire_chroma_palette`, `test_a1_kernel_lifecycle`, and `test_a7_module_catalog`

## Source References

- [../plan/wled-effects-summary/fire-palette-generator-spec.md](../plan/wled-effects-summary/fire-palette-generator-spec.md)
- [../plan/wled-effects-summary/fire-smoothed-target-modulation.md](../plan/wled-effects-summary/fire-smoothed-target-modulation.md)
- [../plan/architecture/A4-warm-flicker-family-reference.md](../plan/architecture/A4-warm-flicker-family-reference.md)
- [../plan/architecture/A4-wled-fire-motion-systems-reference.md](../plan/architecture/A4-wled-fire-motion-systems-reference.md)
- [../../vision-plan/06-rendering-and-effects.md](../../vision-plan/06-rendering-and-effects.md)