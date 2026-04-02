# PicoLED Control Plane Removal Backlog

Purpose: plan and execute removal of the current unified msgbus control runtime, including deletion of the built-in system catalog surface, retirement of the serial adapter module, and capture of any business rules that must survive into a later replacement architecture backlog.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/08-control-interfaces.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/cqrs-contract-boundaries.md`
- `docs/usage/message-bus-parallel-port.md`
- `docs/usage/msgbus-implementation-task-rules.md`
- `docs/backlog/task-lists/002-http-service-layer-replacement-backlog.md`
- `src/msgbus/MessageBus.h`
- `src/msgbus/control/ControlCatalogMessages.h`
- `src/msgbus/system/SystemControlMessageRegistration.h`
- `modules/serial_control/firmware/SerialControlModule.cpp`
- `web/src/api/catalog.js`

## RESET-02 Artifact

- `docs/backlog/plan/control-plane-validation-requirements-capture.md`

## RESET-03 Artifact

- `docs/backlog/plan/control-plane-runtime-consumer-map.md`

## RESET-04 Artifact

- `docs/backlog/plan/control-plane-removal-exit-gate.md`

## Phase B Artifacts

- `docs/backlog/plan/control-plane-removal-handoff-checklist.md`
- `docs/backlog/plan/control-catalog-rehoming-responsibilities.md`
- `docs/backlog/plan/serial-control-removal-disposition.md`

## Phase C Artifacts

- `docs/backlog/plan/http-browser-msgbus-cutover-plan.md`
- `docs/backlog/plan/msgbus-domain-glue-teardown-plan.md`
- `docs/backlog/plan/control-plane-removal-verification-plan.md`

## Phase D Artifacts

- `docs/backlog/plan/first-removal-slice-plan.md`
- `docs/backlog/plan/first-removal-slice-update-checklist.md`

## Phase E Execution Guides

- `docs/backlog/plan/msgbus-runtime-teardown-execution-plan.md`
- `docs/backlog/plan/control-catalog-removal-execution-plan.md`
- `docs/backlog/plan/serial-control-removal-execution-plan.md`
- `docs/backlog/plan/validation-scaffolding-cleanup-plan.md`

## Intent

This backlog is not a narrow refactor of the current control runtime.

It is a deliberate removal plan so that PicoLED no longer depends on:

- the current `src/msgbus/` system as the shared runtime control backbone,
- the built-in control catalog as the semantic discovery surface for browser or transport clients,
- the serial adapter module as a required peer transport in the current architecture,
- the current validation helpers as implicit documentation of business rules.

This backlog does not choose or implement the long-term replacement architecture. It only prepares the repo to remove the current system safely and hands replacement design to a separate backlog.

## Problem Statement

The current control-plane architecture has accumulated too many responsibilities into one evolving seam:

- `src/msgbus/` mixes typed runtime dispatch, JSON boundary registration, and control-catalog exposure.
- The control catalog is consumed as both discovery infrastructure and de facto semantic API description.
- The serial control adapter is coupled to the msgbus JSON-dispatch path rather than a narrow transport-owned contract.
- Validation logic currently acts as a hidden repository of business rules, allowed fields, enum constraints, and policy checks.
- HTTP replacement work is already pushing the repo away from generated control-catalog semantics toward explicit adapter-owned contracts.

Continuing to layer on top of this shape would preserve the architectural confusion instead of removing it.

## Goals

- Remove the current msgbus runtime from the production architecture.
- Remove the built-in system catalog and any frontend/runtime dependence on it as a semantic control surface.
- Remove the serial adapter module from the active architecture unless a later replacement plan deliberately reintroduces serial control with a narrower contract.
- Capture the actual business and policy requirements currently encoded in validation helpers before those helpers are deleted.
- Define the removal boundaries, sequencing, and exit gates needed to retire the current runtime safely.
- Leave behind clear inputs for a separate replacement-architecture backlog rather than implicitly choosing the new architecture here.

## Non-Goals

This backlog does not by itself own:

- redesigning rendering, palette, preset, or effect business behavior,
- inventing a replacement serial protocol in the same change that removes the current serial module,
- adding new browser UI features unrelated to the control-plane reset,
- choosing the long-term replacement control-plane architecture,
- implementing a new control runtime, discovery system, or serial replacement stack,
- preserving compatibility with the current msgbus catalog or serial message envelope formats,
- keeping the current msgbus runtime as a dormant fallback or partial compatibility layer.

## Current Removal Targets

Primary teardown targets:

- `src/msgbus/MessageBus.h` and the runtime built around it
- `src/msgbus/control/ControlCatalogMessages.h` and built-in catalog exposure
- domain registration helpers under `src/msgbus/**` that exist only to support the current runtime and transport-boundary stack
- msgbus JSON-dispatch exposure used by transport adapters
- `modules/serial_control/firmware/SerialControlModule.*`
- `modules/serial_control/firmware/SerialControlStreamFramer.*`
- browser and HTTP code that still treat control-catalog metadata as a semantic API manifest

Important caution:

- removal must not silently drop business rules currently enforced through validation helpers, schema checks, or policy gates in registration code.

## Architecture Constraints

- Follow `docs/usage/app-state-ownership.md` when defining new runtime ownership or mutation paths.
- Preserve the rule that business logic and validation do not fork by transport.
- Treat transport adapters as thin boundaries over explicit service or command/query seams.
- Do not replace the current msgbus runtime with another generic metadata-driven transport registry unless the replacement backlog explicitly proves that need.
- Do not leave the control catalog or serial adapter in place as transitional production architecture once their replacement responsibilities are covered.
- Validation rules that represent real domain policy must be captured in durable documentation before the old runtime helpers are removed.

## Open Questions For The Follow-On Replacement Backlog

These questions are intentionally deferred out of this removal backlog and should be answered by a separate replacement-architecture backlog:

- What is the new primary internal control seam after msgbus removal: existing command/query buses, direct service boundaries, or a different explicit application layer?
- Which transport interfaces remain first-class after the reset, and which are intentionally retired?
- What discovery metadata is still needed for browser or tooling flows once the control catalog is gone?
- Which validation rules are pure payload-schema checks, and which are actual semantic or policy requirements that belong to long-lived domain services?
- Which parts of the current transport-neutral ambition are still worth preserving after HTTP moves to explicit contracts?

## Target Outcome

After this backlog is complete:

- the production architecture no longer depends on `src/msgbus/` as the system control runtime,
- the built-in control catalog is gone,
- the current serial adapter module is removed,
- the repo has durable documentation for business rules that were previously buried in validation helpers,
- the repo has a concrete record of what callers, transports, and validation rules must be accounted for by a future replacement backlog.

## Phase A - Removal Scope and Exit Criteria

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RESET-01 | todo | Lock the removal-only intent and teardown targets for msgbus, control catalog, and serial control | none | This backlog is treated as a removal plan only, not as a replacement-architecture plan or incremental expansion of the current msgbus architecture |
| RESET-02 | done | Capture business requirements hidden in the current validation system before deleting it | RESET-01 | `docs/backlog/plan/control-plane-validation-requirements-capture.md` documents logical requirements currently enforced by validation helpers, including allowed fields, enum restrictions, range checks, idempotency assumptions, readiness rules, and policy rules that must survive the reset |
| RESET-03 | done | Inventory runtime consumers of msgbus dispatch, control catalog metadata, and serial-control ingress | RESET-01 | `docs/backlog/plan/control-plane-runtime-consumer-map.md` documents that the only active production runtime consumers are the HTTP and serial modules, with browser control-catalog dependence flowing through HTTP |
| RESET-04 | done | Define the architectural exit gate for complete retirement of the old control runtime | RESET-01, RESET-02, RESET-03 | `docs/backlog/plan/control-plane-removal-exit-gate.md` defines the hard finish line for removal, including no compatibility layers, no shim paths, no dangling runtime-specific tests, and no production dependency on the old envelopes, registries, or generated metadata |

### Phase A Notes

- `RESET-02` is mandatory and should happen before implementation deletes existing validation helpers.
- `RESET-03` confirms that serial can be dropped as a direct removal target and that HTTP is the only remaining live ingress dependency that still needs cutover.
- `RESET-04` requires clean deletion at the end state: no compatibility layers, no shim adapters, and no tests kept solely to preserve the removed runtime shape.
- Requirement capture should distinguish schema-level structure from real business semantics.
- If a validation rule cannot be justified as durable business behavior, mark it as removable noise rather than carrying it forward by inertia.

## Phase B - Removal Readiness and Handoff Inputs

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RESET-05 | done | Define the removal handoff inputs required from HTTP, browser, and domain owners | RESET-02, RESET-03 | `docs/backlog/plan/control-plane-removal-handoff-checklist.md` defines the concrete handoff checklist for HTTP, browser, and domain-owner teardown responsibilities |
| RESET-06 | done | Identify discovery and client-contract responsibilities that must be rehomed after control-catalog removal | RESET-02, RESET-03 | `docs/backlog/plan/control-catalog-rehoming-responsibilities.md` lists what the control catalog is currently doing and what must be rehomed later versus dropped with the catalog |
| RESET-07 | done | Decide the removal disposition for serial control in this backlog | RESET-03 | `docs/backlog/plan/serial-control-removal-disposition.md` records that serial control is a removal target in this backlog and is not being preserved or redesigned here |

### Phase B Notes

- This phase is still part of removal planning; it should produce handoff inputs, not a new runtime design.
- If the best answer is to retire serial control for now, document that directly instead of preserving a weak abstraction.
- During teardown, if msgbus-dependent HTTP code blocks progress, it is acceptable to comment out obsolete code paths temporarily and delete tests that only preserve the removed runtime behavior.
- Phase B is complete only when HTTP, browser, and serial removal responsibilities are explicit enough that Phase C can cut over consumers without inventing new architecture on the fly.

## Phase C - Consumer Cutover Planning

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RESET-08 | done | Plan cutover of HTTP and browser code away from control-catalog and msgbus assumptions | RESET-05, RESET-06 | `docs/backlog/plan/http-browser-msgbus-cutover-plan.md` defines the staged HTTP and browser cutover away from control-catalog and msgbus assumptions |
| RESET-09 | done | Plan teardown of domain registrations and runtime services that currently depend on msgbus registration helpers | RESET-05 | `docs/backlog/plan/msgbus-domain-glue-teardown-plan.md` gives each affected domain a deletion sequence for msgbus-specific glue and identifies the former centralized wiring root used by the old runtime |
| RESET-10 | done | Plan test and verification coverage for safe removal of the current runtime | RESET-05, RESET-08, RESET-09 | `docs/backlog/plan/control-plane-removal-verification-plan.md` identifies deletable old-runtime tests, mixed tests needing review, and the verification rules for safe teardown |
| RESET-10A | done | Update the HTTP service-layer replacement backlog for control-plane removal and `HttpServerAdvanced` library changes | RESET-08, RESET-09, RESET-10 | `docs/backlog/task-lists/002-http-service-layer-replacement-backlog.md` explicitly reflects both the msgbus-removal implications of this backlog and any behavior, route-registration, testing, or implementation assumptions that changed because of the updated `HttpServerAdvanced` library |

### Phase C Notes

- HTTP cutover should hand surviving REST ownership to `docs/backlog/task-lists/002-http-service-layer-replacement-backlog.md` rather than preserving the old msgbus wrapper.
- The old runtime used a central production wiring root for msgbus registrations and should be treated as the main teardown pivot once ingress cutover is in place.
- Tests that only protect old msgbus registration, control-catalog publication, JSON-envelope dispatch, or serial framing should be deleted rather than repaired.
- `docs/backlog/task-lists/002-http-service-layer-replacement-backlog.md` must stay aligned not only with msgbus-removal consequences but also with live `HttpServerAdvanced` library behavior when that library changes route, handler, or testing assumptions.

## Phase D - Removal Slice Preparation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RESET-11 | done | Sequence the first removal slice so one live dependency is eliminated cleanly | RESET-08, RESET-09, RESET-10 | `docs/backlog/plan/first-removal-slice-plan.md` selects serial-control residue removal as the first slice, with explicit scope, ordering, risks, and success criteria |
| RESET-12 | done | Define repo and documentation updates required during the first removal slice | RESET-11 | `docs/backlog/plan/first-removal-slice-update-checklist.md` names the modules, build files, tests, and docs that should be updated in the first serial-removal slice |

### Phase D Notes

- The first slice should delete serial residue because it is already mostly disconnected and has the lowest live-ingress risk.
- This slice is meant to prove clean deletion discipline before the harder HTTP and browser cutover work.
- Build include paths and current-architecture docs must be updated in the same slice so serial does not linger as dead residue.

## Phase E - Runtime Teardown and Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RESET-13 | done | Remove the current msgbus runtime and registration stack once cutover slices cover live callers | RESET-04, RESET-09, RESET-11 | `src/msgbus/` runtime usage is removed from production paths and the old registration or JSON-dispatch stack is deleted rather than left dormant |
| RESET-14 | done | Remove the built-in control catalog and all semantic client dependence on it | RESET-04, RESET-06, RESET-08, RESET-13 | No runtime or browser flow treats control-catalog data as a semantic control manifest and the built-in catalog implementation is removed |
| RESET-15 | done | Remove the serial adapter module and any transport-specific framing code tied to the old runtime | RESET-04, RESET-07, RESET-11 | `modules/serial_control/` is deleted or fully retired from active builds and no remaining production path depends on its msgbus framing or dispatch model |
| RESET-16 | done | Delete stale validation scaffolding that only existed to support the old runtime shape | RESET-02, RESET-13, RESET-14, RESET-15 | Old validation helpers that were only transport/runtime scaffolding are removed, while durable business requirements are preserved in documented handoff artifacts for the follow-on replacement backlog |

### Phase E Notes

- Phase E is execution work, not planning-complete work; these task statuses stay `todo` until code and tests are actually removed.
- The execution guides above define the deletion order and guard rails so teardown can proceed without adding compatibility shims.
- Serial removal is complete as the first concrete deletion slice.
- HTTP no longer projects msgbus-generated routes, the built-in control catalog is gone, and browser pages now depend on the checked-in HTTP API surface instead of runtime catalog discovery.
- The old `src/msgbus/` runtime tree and its dedicated native validation scaffolding are deleted from the repo.

## Phase F - Exit Gate

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RESET-17 | done | Enforce a clean-architecture exit gate for the reset | RESET-13, RESET-14, RESET-15, RESET-16 | The old msgbus runtime, control catalog, serial adapter module, and their compatibility helpers are absent from active production architecture, documentation, and tests |
| RESET-18 | done | Verify captured business rules remain visible after teardown | RESET-02, RESET-16, RESET-17 | The repo can point to durable documentation or surviving ownership seams for the previously captured validation-driven business requirements and no critical behavior is preserved only by accident |

### Phase F Notes

- Active usage and vision docs no longer present `src/msgbus/`, transport-binding metadata, or the control catalog as current implementation guidance.
- Surviving helper code needed by rendering and output parsing now lives under neutral utility and rendering namespaces instead of msgbus compatibility namespaces.
- The captured business-rule handoff artifacts from `RESET-02` remain the durable reference for validation-driven requirements that survived the teardown.

## Suggested Execution Order

1. Capture current business requirements from validation before deleting anything.
2. Define the removal handoff inputs before touching live consumers.
3. Remove control-catalog dependence from HTTP and browser flows as part of the broader teardown plan, not as an isolated cleanup.
4. Choose an explicit serial-control disposition rather than letting the old module linger.
5. Eliminate one live dependency slice first, then tear down the old runtime aggressively once cutover steps are proven.
6. Delete runtime scaffolding and adapter code rather than preserving dormant fallback layers.

## Primary Risks

- Accidentally deleting real business rules because they currently live inside validation helpers or registration code.
- Accidentally turning this backlog into a stealth replacement-design backlog instead of a removal backlog.
- Leaving the control catalog half-alive as hidden frontend or tooling infrastructure.
- Retiring serial transport code without clearly documenting whether serial control is intentionally gone or merely deferred.
- Letting HTTP-specific work redefine the eventual control architecture without a separate replacement backlog.
- Drifting away from `app-state-ownership.md` and creating new cross-task mutation ambiguity during the rewrite.

## Success Criteria

- A new engineer can explain the control-plane architecture without reading msgbus registration helpers or control-catalog metadata.
- Business rules formerly enforced through validation helpers are documented and intentionally rehomed.
- HTTP and browser flows no longer depend on generated control-catalog semantics from the removed runtime.
- The current serial adapter module is intentionally gone or clearly retired by this backlog.
- The repo no longer presents `src/msgbus/` as the production control runtime.