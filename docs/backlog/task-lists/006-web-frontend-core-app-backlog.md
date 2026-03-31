# PicoLED Web Frontend Core App Backlog

Purpose: implement the core `web_frontend` pages and shared browser-side behaviors required by the proposed UX, including Home, Effects, Palettes, Segments, Library, Settings entry flows, and migration of composite runtime behavior into `web_frontend` while keeping the composite editor as a separate advanced module.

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
- Output-management UI is intentionally out of scope for this backlog until the output capability and hardware-availability queries in `996-hardware-manager-integration-backlog.md` exist.

## Scope

This backlog owns:

- page implementations under `modules/web_frontend/web/` for the core destination set,
- shared browser-side hydration and interaction logic needed by those pages,
- page-local styling and component-level utilities that stay inside `web_frontend`,
- integration of runtime-facing composite browsing and launch flows into the core UX,
- separation of composite editor entry from the core runtime page set.

This backlog does not own:

- shell-owned navigation or chrome behavior,
- backend contract or msgbus implementation,
- output capability discovery or hardware-availability queries for future output-management screens,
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
- Do not start output-management UI under this backlog until the output capability catalog and live hardware-availability queries owned by `996-hardware-manager-integration-backlog.md` are implemented.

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
| WFC-07 | todo | Implement the Effects page as the canonical effect curation and launch surface | WFC-01, WFC-02, WFC-03 | Effects supports curated effect browsing, runtime-facing composite entries, filtering, inspect state, and apply-to-target flow |
| WFC-08 | todo | Implement the Palettes page as the canonical palette curation and launch surface | WFC-01, WFC-02, WFC-03 | Palettes supports curated palette browsing, preview or inspect state, direct apply, and target-aware launch flow |
| WFC-09 | todo | Implement the single-color palette fast path within the Palettes experience and Home launcher slices | WFC-03, WFC-04, WFC-08 | Users can pick one color and apply a one-color palette without entering advanced palette editing workflows |

## Phase D - Segments, Library, And Settings Entry Flows

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-10 | todo | Implement the Segments page with aggregate segment summaries and target-scope clarity | WFC-01, WFC-02 | Segments exposes list and summary flows that make target scope obvious and connect cleanly to effect or palette application |
| WFC-11 | todo | Implement the Library page for presets, saved composite entries, and reusable saved items | WFC-01, WFC-02, WFC-03 | Library supports browsing and launching reusable saved items without becoming the composite editor |
| WFC-12 | todo | Implement the Settings landing or entry flow aligned with the shell-owned settings branch | WFC-01 | The core app exposes the intended Settings entry experience without redefining shell route ownership |

## Phase E - Composite Runtime Migration Into `web_frontend`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-13 | todo | Identify and extract runtime-facing composite browse or apply logic that should move into `web_frontend` | WFC-01, WFC-03 | The repo identifies which composite browser, store, and launch behaviors belong to the core app versus the separate editor module |
| WFC-14 | todo | Move saved composite runtime browsing and launch flows into Effects, Home, and Library | WFC-07, WFC-11, WFC-13 | Runtime-facing composite entries appear as first-class playable items in the core app without requiring the editor module page |
| WFC-15 | todo | Keep the composite editor module as a separate advanced tool entry | WFC-13, WFC-14 | The composite editor remains its own module-owned page and tool workflow, while the core runtime UX no longer depends on it for everyday browsing and apply behavior |
| WFC-16 | todo | Remove obsolete duplication between the migrated composite runtime path and the separate editor module | WFC-14, WFC-15 | Runtime-facing composite logic is owned in one place, while editor-only authoring and validation concerns stay isolated |

## Phase F - Shared UX Hardening

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-17 | todo | Add tests for Home, Effects, Palettes, Segments, Library, and runtime composite launch flows | WFC-04, WFC-05, WFC-07, WFC-08, WFC-09, WFC-10, WFC-11, WFC-14 | Browser-side tests cover the core page view models, breakpoint behavior, curated launch flows, one-color launch, and runtime composite integration |
| WFC-18 | todo | Update frontend docs and page-entry conventions after the core app rollout lands | WFC-17 | The docs describe the implemented core page set, runtime composite ownership split, and shared frontend utilities rather than only the proposed UX |

## Suggested Execution Order

1. Freeze the core page inventory and shared view-model or helper seams first.
2. Land Home, Effects, and Palettes before the secondary pages because they define the core UX model.
3. Land the one-color palette fast path with the Palettes work rather than as a later add-on.
4. Migrate runtime-facing composite flows into `web_frontend` before polishing Library so the reusable saved-item model settles once.
5. Keep the composite editor separate throughout the migration and finish by removing duplicated runtime logic.

## Backlog Cross-References

- Backend work: `docs/backlog/task-lists/004-backend-ux-support-backlog.md`
- Shell work: `docs/backlog/task-lists/005-web-shell-ux-implementation-backlog.md`
- Output capability and hardware discovery: `docs/backlog/task-lists/996-hardware-manager-integration-backlog.md`
