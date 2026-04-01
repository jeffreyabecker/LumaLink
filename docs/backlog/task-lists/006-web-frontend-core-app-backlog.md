# PicoLED Web Frontend Core App Backlog

Purpose: implement the core `web_frontend` pages and shared browser-side behaviors required by the proposed UX, including Home, Effects, Palettes, Segments, Library, and migration of composite runtime behavior into `web_frontend` while keeping the composite editor as a separate advanced module.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/web-landing-page-ux-recommendations.md`
- `docs/usage/web-ui-module-integration-architecture.md`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`

## Current Audit Summary

The browser-side shell and build pipeline exist, but the core app experience still needs substantial page work.

- The shell can emit and enhance static pages, but the proposed Home, Effects, Palettes, Segments, and Library flows do not yet exist as finished page implementations.
- The existing `web_frontend` landing page is still lightweight and does not yet implement the proposed overview, curated launch, and attention surfaces.
- The current app does not yet expose a dedicated Palettes destination or single-color palette fast path in the browser UX.
- Composite runtime browsing and apply behavior still live conceptually outside the main `web_frontend` experience and need to be rolled into the core app.
- The separate composite editor module should remain available as an advanced tool rather than being absorbed into the everyday page set.
- Output capability and hardware-availability groundwork for output-management screens now exists, but the corresponding browser UX still needs to be planned and implemented as a later phase of this backlog.

## Scope

This backlog owns:

- page implementations under `modules/web_frontend/web/` for the core destination set,
- shared browser-side hydration and interaction logic needed by those pages,
- page-local styling and component-level utilities that stay inside `web_frontend`,
- integration of runtime-facing composite browsing and launch flows into the core UX,
- output-management screens that consume the existing output capability and hardware-availability reads,
- separation of composite editor entry from the core runtime page set.

This backlog does not own:

- shell-owned navigation or chrome behavior,
- backend contract or msgbus implementation,
- output capability discovery or hardware-availability queries themselves,
- advanced composite JSON authoring UI within the core app pages,
- non-core module tools such as Render Stream.

## Implementation Rules

- Keep page implementations framework-free and aligned with the existing Vite plus vanilla JavaScript architecture.
- Keep Home as an overview and launcher, not as a dense all-in-one editor.
- Keep breakpoint behavior intentional: mobile defaults to coarse summary plus curated launch actions; desktop can expose richer active-state summaries.
- Treat Effects and Palettes as separate core destinations with distinct curation surfaces.
- Treat the single-color palette picker as a first-class palette-launch path, not as an advanced palette authoring detour.
- Move runtime-facing composite browse, apply, and summary behavior into `web_frontend`, but keep the composite editor itself as a separate advanced page under Tools.
- Keep browser-side state as a projection over backend-owned contracts; do not create new browser-side sources of truth for runtime control state.
- Treat output-management UI as a distinct dedicated page set inside this backlog that consumes the existing capability catalog and live hardware-availability queries without redefining those backend contracts.

## Phase A - Core Page Contracts And Shared Browser Utilities

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-01 | todo | Define the page inventory and route-to-file mapping for Home, Effects, Palettes, Segments, Library, and Settings entry flows | none | The `web_frontend` module has one documented page inventory and source layout that matches the shell destination map |
| WFC-02 | todo | Define shared frontend view-model adapters for overview, segment summaries, curated launch slices, and capability hints | WFC-01 | `web_frontend` has one consistent client-side adaptation seam for the aggregate backend payloads used across Home and the core pages |
| WFC-03 | todo | Define shared browser utilities for palette launch, one-color apply, and runtime composite launch | WFC-01, WFC-02 | The core app has reusable browser-side helpers for invoking the finalized palette and composite runtime contracts without duplicating glue across pages |

## Phase B - Home Page Implementation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-04 | todo | Implement the new Home page hero, active summary, curated launch slices, and attention region | WFC-01, WFC-02 | Home presents the overview and launcher behavior described in the UX note without becoming a parameter editor |
| WFC-05 | todo | Implement breakpoint-aware Home behavior for desktop versus mobile | WFC-04 | Desktop shows richer active summaries while mobile emphasizes concise status, curated actions, and drill-in paths |
| WFC-06 | todo | Implement Home quick actions for power, brightness, Effects, Palettes, Segments, and Settings navigation | WFC-03, WFC-04 | Home exposes the intended shell or page actions without duplicating shell-owned chrome responsibilities |

## Phase C - Effects And Palettes Core Destinations

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-07 | todo | Implement the Effects page as the canonical effect curation surface | WFC-01, WFC-02, WFC-03 | Effects supports curated effect browsing, runtime-facing composite entries, filtering, inspect state, and handoff into the main launch flows without becoming a second Home page |
| WFC-08 | todo | Implement the Palettes page as the canonical palette curation surface | WFC-01, WFC-02, WFC-03 | Palettes supports curated palette browsing, preview or inspect state, and target-aware handoff into the main launch flows while Home remains the primary launcher |
| WFC-09 | todo | Implement the single-color palette fast path within the Palettes experience and Home launcher slices | WFC-03, WFC-04, WFC-08 | Users can pick one color and apply a one-color palette without entering advanced palette editing workflows |

## Phase D - Output Management Screens

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-19 | done | Define the output-management page inventory, route ownership, and view-model seams for configured outputs, capability hints, and live availability state | WFC-01, WFC-02 | `web_frontend` has one clear output-management page shape and client adaptation seam that consumes the existing output capability and availability reads without inventing new browser-owned source data |
| WFC-20 | done | Implement output list and inspect flows that distinguish configured outputs, supported output types, and temporarily unavailable hardware-backed options | WFC-19 | Users can browse existing outputs, inspect type-specific configuration shape and description data, and see the difference between static support and live availability without reverse-engineering backend payloads |
| WFC-21 | done | Implement output create or edit entry flows that render per-type field shapes from descriptor-backed metadata and respect availability constraints | WFC-19, WFC-20 | Output-management screens can drive create or edit flows from the backend-provided per-type metadata, while clearly blocking or explaining unavailable hardware-backed options |
| WFC-22 | done | Add browser-side tests and documentation for output-management browsing, type-specific form projection, and availability-aware UX behavior | WFC-20, WFC-21 | Tests cover capability-versus-availability presentation and per-type field projection, and the docs describe the output-management page ownership and dependency on backend-provided output metadata |

## Phase E - Segments And Library Flows

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-10 | todo | Implement the Segments page with aggregate segment summaries and target-scope clarity | WFC-01, WFC-02 | Segments exposes list and summary flows that make target scope obvious and connect cleanly to effect or palette application |
| WFC-11 | todo | Implement the Library page for presets, saved composite entries, and reusable saved items | WFC-01, WFC-02, WFC-03 | Library supports browsing and launching reusable saved items without becoming the composite editor |

## Phase F - Composite Runtime Migration Into `web_frontend`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-13 | done | Identify and extract runtime-facing composite browse or apply logic that should move into `web_frontend` | WFC-01, WFC-03 | The repo identifies which composite browser, store, and launch behaviors belong to the core app versus the separate editor module |
| WFC-14 | done | Move saved composite runtime browsing and launch flows into Effects, Home, and Library | WFC-07, WFC-11, WFC-13 | Runtime-facing composite entries appear as first-class playable items in the core app without requiring the editor module page |
| WFC-15 | done | Keep the composite editor module as a separate advanced tool entry | WFC-13, WFC-14 | The composite editor remains its own module-owned page and tool workflow, while the core runtime UX no longer depends on it for everyday browsing and apply behavior |
| WFC-16 | done | Remove obsolete duplication between the migrated composite runtime path and the separate editor module | WFC-14, WFC-15 | Runtime-facing composite logic is owned in one place, while editor-only authoring and validation concerns stay isolated |

## Phase G - Shared UX Hardening

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-17 | todo | Add tests for Home, Effects, Palettes, Segments, Library, and runtime composite launch flows | WFC-04, WFC-05, WFC-07, WFC-08, WFC-09, WFC-10, WFC-11, WFC-14 | Browser-side tests cover the core page view models, breakpoint behavior, curated launch flows, one-color launch, and runtime composite integration |
| WFC-18 | todo | Update frontend docs and page-entry conventions after the core app rollout lands | WFC-17 | The docs describe the implemented core page set, runtime composite ownership split, and shared frontend utilities rather than only the proposed UX |

## Suggested Execution Order

1. Freeze the core page inventory and shared view-model or helper seams first.
2. Land Home, Effects, and Palettes before the secondary pages because they define the core UX model.
3. Land the one-color palette fast path with the Palettes work rather than as a later add-on.
4. Land output-management screens once the core page seams are stable so they can reuse the settled browser-side adaptation patterns and the existing backend capability reads.
5. Follow output management with Segments and Library work so the broader app navigation model stays coherent.
6. Migrate runtime-facing composite flows into `web_frontend` before final hardening so the reusable saved-item model settles once.
7. Keep the composite editor separate throughout the migration and finish by removing duplicated runtime logic.

## Backlog Cross-References

- Backend work: `docs/backlog/task-lists/004-backend-ux-support-backlog.md`
- Shell work: `docs/backlog/task-lists/005-web-shell-ux-implementation-backlog.md`
- Output capability and hardware discovery groundwork: `docs/backlog/task-lists/996-hardware-manager-integration-backlog.md`
