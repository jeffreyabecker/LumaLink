# Effect Settings And Scene Resolution Backlog

Purpose: define and sequence the work needed to move effect and palette control-contract ownership out of runtime classes, centralize authored-value policy in Scene application, and compile authored values into runtime payloads before render-time application.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/16-effect-settings-spec-and-scene-resolution.md`
- `docs/vision-plan/06-rendering-and-effects.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/15-scene-library-and-storage.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/cqrs-contract-boundaries.md`

## Problem Statement

The current effect-settings and Scene-application pipeline still spreads policy across runtime, persistence, and control seams:

- effect registration still carries UI-facing metadata,
- effect runtime classes still parse authored values or descriptor-shaped inputs,
- `RenderingManager` still owns too much normalization policy,
- Scene application is not yet the single owner of authored-value coercion, defaulting, validation, and compilation,
- palette parameter controls currently depend on descriptor shapes that have historically been coupled to effect metadata.

This creates avoidable coupling between runtime render engines and control-surface contracts, makes Scene apply harder to reason about, and increases the cost of evolving either effect or palette authoring independently.

## Scope

This backlog owns:

- externalized effect settings contract planning,
- separate effect and palette control-model planning,
- Scene-owned authored-value normalization and compilation,
- runtime-boundary simplification for effect and palette application,
- HTTP and catalog contract rollout needed to expose the new ownership model,
- test and documentation follow-through needed to make the new split authoritative.

This backlog does not own:

- browser UX or page implementation work,
- shipped presets for effects, palettes, or scenes,
- render-side Scene execution,
- generic trait-based serialization frameworks.

## Architectural Rules

- Treat effect and palette runtime implementations as render engines, not UI-contract owners.
- Keep authored configured state and Scene definitions in authored-domain form.
- Keep runtime payloads private, compiled, and non-persisted.
- Make `SceneApplicationService` the primary owner of authored-value resolution, coercion, validation, default fill, and compilation.
- Keep `RenderingManager` as configured-state owner and `SceneManager` as Scene-definition owner.
- Split effect and palette control models explicitly. Shared primitives are acceptable, but palette metadata must not be a disguised reuse of effect-descriptor ownership.

## Phase A - Architecture Lock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ESR-01 | done | Lock the ownership boundaries for effect settings, palette controls, Scene application, and runtime rendering | none | The backlog and linked docs state that runtime classes are not the source of browser-facing descriptor metadata and that Scene application owns authored-value policy |
| ESR-02 | done | Define the canonical split between Effect Control Model and Palette Control Model | ESR-01 | The repo has a stable statement of what is shared between the two descriptor families and what must remain independently versioned |
| ESR-03 | done | Update state-ownership and CQRS notes to match the new authored-policy owner | ESR-01, ESR-02 | `docs/usage/app-state-ownership.md` and any needed contract-boundary docs record the new ownership model without ambiguity |

## Phase B - Contract Ownership Extraction

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ESR-04 | todo | Add a Scene/control-side provider seam for effect settings contracts | ESR-01 | There is an explicit owner-local contract definition path for effect metadata outside runtime effect classes |
| ESR-05 | todo | Add a separate Scene/control-side provider seam for palette control contracts | ESR-02 | Palette authored metadata is provided by a dedicated palette contract seam rather than effect registration metadata |
| ESR-06 | todo | Stop treating `EffectRegistration::parameters` as the authoritative UI-contract source | ESR-04 | Runtime registration is reduced to thin identity and factory metadata, with contract ownership moved out |
| ESR-07 | todo | Define catalog and control-surface reads to emit data from the new contract providers | ESR-04, ESR-05, ESR-06 | Device-owned catalog or read-model outputs are sourced from the externalized contracts instead of runtime registration metadata |

## Phase C - Scene-Owned Authored Policy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ESR-08 | todo | Define the authored-value coercion, default-fill, clamp, and validation matrix under Scene application | ESR-01, ESR-02 | The repo has one explicit policy for target-type coercion, missing-value handling, and range or enum validation |
| ESR-09 | todo | Move full authored normalization into `SceneApplicationService` or an owner-local seam under it | ESR-08 | Scene application becomes the single normalization owner for effect and palette authored values |
| ESR-10 | todo | Reduce `RenderingManager` normalization work to commit-time guardrails only | ESR-09 | `RenderingManager` persists authored state and enforces only narrow commit safety checks, not effect-family policy |
| ESR-11 | todo | Define one-time migration rules for legacy configured state or Scene records that depend on older coercion semantics | ESR-08, ESR-09 | Migration strategy is documented without introducing long-lived dual semantics |

## Phase D - Scene-Owned Compilation And Runtime Boundary Simplification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ESR-12 | todo | Define owner-local compile hooks that turn effect authored values into runtime payloads | ESR-04, ESR-09 | At least one pilot effect family has a clear compile path from authored values to private runtime payloads |
| ESR-13 | todo | Define owner-local compile hooks that turn palette authored values into runtime payloads | ESR-05, ESR-09 | Palette runtime code consumes compiled payloads without parsing authored descriptor data |
| ESR-14 | todo | Change the apply path to hand compiled payloads across the render boundary | ESR-12, ESR-13 | Scene apply and runtime apply pass compiled payloads rather than loosely typed authored key-value maps where the new path exists |
| ESR-15 | todo | Remove authored-value parsing and UI-descriptor dependency from pilot runtime classes | ESR-14 | Pilot effect and palette runtime classes consume runtime-state payloads only and no longer own control-surface parsing behavior |

## Phase E - HTTP, Catalog, And Frontend Prerequisites

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ESR-16 | todo | Split HTTP-exposed contract payloads for effect controls and palette controls | ESR-07 | Control clients can fetch effect and palette metadata through distinct, explicit contract families |
| ESR-17 | todo | Preserve palette parameter UI compatibility through the control boundary during the split | ESR-05, ESR-16 | Palette parameter controls remain device-contract-driven and do not regress during effect metadata extraction |
| ESR-18 | todo | Align generated catalog or OpenAPI outputs with the new contract ownership model | ESR-16 | Generated API descriptions and client-facing docs no longer imply that runtime effect registration owns UI descriptors |

## Phase F - Pilot Rollout And Validation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ESR-19 | todo | Migrate a small pilot set of effect families to the externalized-contract plus compiled-payload path | ESR-12, ESR-14, ESR-18 | At least one representative effect family uses the new ownership and apply model end to end |
| ESR-20 | todo | Migrate a small pilot set of palette families to the separate palette-contract plus compiled-payload path | ESR-13, ESR-14, ESR-17 | At least one representative palette family uses the new ownership and apply model end to end |
| ESR-21 | todo | Add native tests covering Scene apply, normalization, and compiled runtime application for pilot families | ESR-19, ESR-20 | Native tests prove authored resolution, defaulting, validation, and runtime compilation behavior for the pilot path |
| ESR-22 | todo | Add contract tests for catalog or HTTP outputs covering the effect versus palette split | ESR-16, ESR-17, ESR-18 | Tests verify that effect and palette contract payloads are distinct, stable, and sufficient for control clients |

## Phase G - Cleanup And Exit Criteria

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ESR-23 | todo | Mark superseded effect-registration and runtime-parse assumptions in the docs | ESR-19, ESR-20 | Older docs no longer describe runtime effect classes as the source of UI-facing settings metadata |
| ESR-24 | todo | Define the steady-state contract for thin runtime registration after migration | ESR-06, ESR-23 | The repo has a stable description of what remains in runtime registration and what is permanently externalized |
| ESR-25 | todo | Define exit criteria for declaring the architecture transition complete | ESR-21, ESR-22, ESR-23, ESR-24 | The backlog states the documentation, runtime, contract, and test conditions that must all be satisfied before the old model is considered retired |

## Sequencing Notes

- Start by locking ownership and contract boundaries before moving runtime apply seams.
- Preserve authored-domain persistence throughout the transition.
- Treat palette contract work as a first-class track, not as a compatibility afterthought to effect refactoring.
- Prefer pilot-family rollout before broad migration so the compile and apply path can be validated with native tests.
- Keep frontend follow-through limited to contract and API prerequisites until a dedicated UI implementation task exists.

## Source References

- [../../vision-plan/16-effect-settings-spec-and-scene-resolution.md](../../vision-plan/16-effect-settings-spec-and-scene-resolution.md)
- [../../vision-plan/06-rendering-and-effects.md](../../vision-plan/06-rendering-and-effects.md)
- [../../vision-plan/07-web-and-http.md](../../vision-plan/07-web-and-http.md)
- [../../vision-plan/15-scene-library-and-storage.md](../../vision-plan/15-scene-library-and-storage.md)
- [../../usage/app-state-ownership.md](../../usage/app-state-ownership.md)
- [../../usage/cqrs-contract-boundaries.md](../../usage/cqrs-contract-boundaries.md)