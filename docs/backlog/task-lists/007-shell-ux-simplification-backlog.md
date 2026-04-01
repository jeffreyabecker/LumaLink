# PicoLED Shell UX Simplification Backlog

Purpose: reduce navigation chrome, nesting, static status noise, and redundant heading treatment in the current shell so mobile and dense control screens can stay focused on control and launch actions instead of shell ornament.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/web-landing-page-ux-recommendations.md`
- `docs/usage/web-ux-backend-contracts.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/web-ui-module-integration-architecture.md`
- `docs/backlog/task-lists/004-backend-ux-support-backlog.md`
- `docs/backlog/task-lists/005-web-shell-ux-implementation-backlog.md`
- `docs/backlog/task-lists/006-web-frontend-core-app-backlog.md`

## Current Audit Summary

The first shell implementation established useful shell-owned seams, but it also made several UX problems concrete.

- The persistent phone bottom navigation claims too much height for a mobile Home surface whose real job is curated launch plus fast control.
- The phone and tablet bottom edge should be reimagined as a shell-owned utility-first action dock for power, brightness, status exceptions, and menu access rather than as a permanent row of destinations.
- The current shell and page treatment spends too much visual budget on nested framing, grouped wrappers, and repeated card-level hierarchy.
- The static status-pill list communicates too much healthy-state information all the time and not enough exceptional-state information when it matters.
- Eyebrow usage is inconsistent and sometimes downgrades or duplicates important labels rather than clarifying scope.

## Scope

This backlog owns:

- revised compact-breakpoint bottom-edge shell policy built around a utility-first mobile action dock,
- shell and page-level visual hierarchy simplification,
- dynamic status visibility policy and any required backend support,
- heading and eyebrow usage rules for shell-owned surfaces,
- test and documentation updates needed to stabilize the simplified shell contract.

This backlog does not own:

- page-specific feature authoring unrelated to shell simplification,
- new module-defined navigation branches,
- unrelated visual redesign of feature pages,
- transport or control-surface work beyond what is required for dynamic shell status behavior.

## Implementation Rules

- Treat mobile Home as a launcher and control surface first, and a navigation hub second.
- Treat phone and tablet compact layouts as sharing one shell-owned utility-first mobile action dock instead of separate bottom-edge patterns.
- Keep power, brightness, exception status, and menu access one gesture away from the dock.
- Require desktop headers to surface the same power, brightness, exception status, and menu-entry information carried by the compact-breakpoint dock.
- Require every persistent shell element to justify its constant use of vertical space.
- Collapse healthy state; expand exceptional state.
- Prefer one strong shell frame plus flatter content sections over nested card-on-card treatment.
- Use one visible title per region by default; only use eyebrows when they add distinct semantic context.
- Keep any new backend status support projection-oriented and aligned with `docs/usage/app-state-ownership.md`.

## Phase A - Re-Baseline Compact Breakpoints Around A Utility-First Mobile Action Dock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SSX-01 | done | Decide the default utility-first mobile action dock model for compact breakpoints | none | The repo documents one shared phone and tablet dock model, including Power as a direct action, Brightness as a compact slider panel, Status as an exception-driven panel, and Menu as the primary route launcher, with rationale tied to launch-surface and fast-control goals |
| SSX-02 | done | Define the global shell policy for when the compact-breakpoint dock is utility-first, contextual, or minimized and how desktop mirrors it in the header | SSX-01 | Shell policy explicitly states the global breakpoint-wide rules for the compact-breakpoint dock and how desktop headers always expose the same dock information without rendering the dock itself |
| SSX-03 | done | Update shell navigation generation, template rules, and desktop header contracts to support the dock model | SSX-01, SSX-02 | Generated shell metadata and templates can express the shared compact-breakpoint dock model, panel triggers, menu-owned route access, and desktop header mirroring without page-local hacks |

Phase A completion note:

- The dock model and global shell policy are now documented in `docs/usage/web-landing-page-ux-recommendations.md`.
- The shell template, emitted metadata, and desktop header mirroring contract are now documented in `docs/usage/web-ui-module-integration-architecture.md`.
- Remaining work for the dock now belongs to implementation, testing, and later hardening phases rather than Phase A policy definition.

## Phase B - Flatten Visual Hierarchy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SSX-04 | done | Define shell and page anti-nesting layout rules | none | The docs define when a section earns a card, when full-width layout should be used, and which nested framing patterns are no longer allowed |
| SSX-05 | done | Audit current shell and Home framing against the anti-nesting rules | SSX-04 | The repo has one concrete audit of current shell wrappers, grouped containers, and repeated card hierarchy that identifies what should be removed, merged, or restyled |
| SSX-06 | done | Simplify shell-owned wrappers, section framing, and spacing tokens to implement the flatter hierarchy | SSX-05 | The shell uses fewer visible frames, flatter section grouping, and better density on phones without losing task clarity |

Phase B progress note:

- The anti-nesting rules and concrete shell/Home framing audit are now documented in `docs/usage/web-landing-page-ux-recommendations.md`.
- The shell template contract now states that `app-shell` provides the primary page frame and that module pages should default to open flow sections instead of recreating full-page chrome in `docs/usage/web-ui-module-integration-architecture.md`.
- The shared top shell chrome now uses one primary framed surface while the landing-page content defaults to open flow layout inside the page container, closing SSX-06's flatter-hierarchy implementation pass.

Phase B completion note:

- The shell simplification policy, concrete audit, and first implementation pass are now complete.
- Remaining follow-up now moves to status simplification, title hierarchy cleanup, tests, and later shell hardening phases.

## Phase C - Dynamic Status And Noise Reduction

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SSX-07 | done | Define the healthy-state collapse policy for shell status surfaces | none | The shell docs specify which statuses stay visible in steady healthy state, which collapse into summary copy, and which only appear when exceptional |
| SSX-08 | done | Decide whether existing reads are sufficient for dynamic shell status or whether a dedicated compact status projection is required | SSX-07 | The repo records a clear contract decision for shell status: client-composed from existing reads with a freshness policy, or backed by a new compact backend projection |
| SSX-09 | done | Implement the simplified control-strip status model and exceptional-state expansion behavior | SSX-07, SSX-08 | Healthy shell state no longer renders a permanent three-pill list, while reconnecting, degraded, stale, or override conditions expand clearly and consistently |
| SSX-10 | done | Verify freshness and live-update behavior for dynamic shell status | SSX-08, SSX-09 | The chosen polling, targeted refresh, or event strategy keeps shell status current enough that collapsed healthy state does not hide meaningful change |

Phase C completion note:

- The shell status collapse rules and freshness policy are now documented in `docs/usage/web-landing-page-ux-recommendations.md` and `docs/usage/web-ux-backend-contracts.md`.
- The shell keeps the existing frontend-owned composition path from `system.runtime.status.get` and `system.global-light.get`; no dedicated compact status projection was required for this phase.
- The current shell now collapses healthy status into a calmer summary, expands degraded or stale states back into explicit pills, and refreshes runtime plus global-light state through targeted updates plus lightweight polling.

## Phase D - Heading And Eyebrow Hierarchy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SSX-11 | done | Define shell-wide title, subtitle, and eyebrow usage rules | none | The docs clearly state when eyebrows are allowed, when titles stand alone, and how device or app identity should be treated in shell chrome |
| SSX-12 | done | Remove redundant eyebrow treatments and promote primary identity labels in shell-owned surfaces | SSX-11 | Shell-owned headers and cards no longer duplicate the same label in eyebrow and title form, and primary identity text is styled as primary content |

Phase D completion note:

- The shell-wide title and eyebrow rules are now documented in `docs/usage/web-landing-page-ux-recommendations.md`.
- The shared shell header, Home bootstrap page, and generated settings overview no longer use redundant eyebrow-plus-title stacks for the same label.
- Remaining work now shifts to validation closure and final simplification documentation in Phase E.

## Phase E - Validation And Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SSX-13 | done | Add or update tests for dock behavior, desktop header mirroring, status collapse, and simplified shell chrome | SSX-03, SSX-06, SSX-09, SSX-12 | Frontend tests cover dock trigger visibility on phone and tablet, compact panel behavior for brightness, status, and menu, desktop header mirroring of dock information, simplified status rendering, and the removal of redundant shell hierarchy where behavior is shell-owned |
| SSX-14 | done | Update shell and frontend docs after the simplification pass lands | SSX-13 | The repo documents the implemented simplified shell rules instead of only the first-pass responsive shell design |

Phase E progress note:

- Dock-trigger, compact-panel, status-collapse, and simplified shell-chrome coverage now exists in the frontend test suite, closing the validation pass for the implemented dock model.
- The UX, shell-architecture, and backend-contract notes now describe the landed compact dock, shared panel surface, healthy-state collapse behavior, and current desktop mirroring approach.

Phase E completion note:

- The shell simplification backlog is now fully closed.
- The repo docs now describe the implemented dock model, simplified shell chrome, current status freshness strategy, and shell-owned build-time template behavior instead of leaving those points as future-facing policy only.

## Suggested Execution Order

1. Re-baseline compact breakpoints around one shared utility-first mobile action dock before touching shell markup.
2. Define anti-nesting rules before doing visual cleanup so the flattening pass has an explicit standard.
3. Decide the shell-status contract before changing control-strip rendering.
4. Clean up heading hierarchy after the larger shell structure is flatter.
5. Finish with tests and doc updates so later page work inherits the simplified shell rules.

## Backlog Cross-References

- Existing shell implementation baseline: `docs/backlog/task-lists/005-web-shell-ux-implementation-backlog.md`
- Backend UX contract work: `docs/backlog/task-lists/004-backend-ux-support-backlog.md`
- Core page work: `docs/backlog/task-lists/006-web-frontend-core-app-backlog.md`