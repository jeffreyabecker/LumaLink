# PicoLED Web Shell UX Implementation Backlog

Purpose: implement the shell-owned navigation, responsive chrome, global controls, status surfaces, and page-policy behavior proposed in `docs/usage/web-landing-page-ux-recommendations.md`.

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

The build-time shell and responsive runtime seams already exist, but they stop well short of the proposed UX.

- Shell-owned page metadata, static navigation generation, and responsive shell enhancement are already in place.
- The shell now renders a shell-owned header with device identity, connection state, runtime health, a notifications region, and a first-pass global control strip for power, brightness, and scope summary.
- The shell destination map is now frozen in generated metadata and rendered through a shell-owned desktop and tablet rail plus a phone bottom-nav and More split.
- The shell now owns the dedicated phone More surface for lower-frequency destinations together with shell-owned active-state and open-close behavior.
- The shell now applies breakpoint-aware status density so phone layouts stay compact while desktop and tablet retain richer shell summaries and sticky shell chrome.
- The shell now hydrates shared chrome from one shell-owned overview source built on the existing runtime-status and global-light reads, rather than keeping fetch composition embedded in page-local logic.
- The shell now derives shared diagnostics and override banner state from those same existing reads, keeping the shell on one frontend-owned projection path while duplicate backend overview or diagnostics APIs remain deferred.
- The shell does not yet distinguish runtime-facing composite availability from advanced composite editor availability.

## Scope

This backlog owns:

- shell navigation model updates,
- responsive header and control-strip implementation,
- shell-owned status, notifications, and override surfaces,
- compact-shell density and empty-state presentation policy,
- page-policy and route framing updates,
- mobile More surface behavior,
- shell hydration from backend overview or diagnostics contracts.

This backlog does not own:

- backend msgbus or transport contracts,
- page-specific business logic beyond shell framing,
- advanced composite editor UI,
- module-defined shell layout mutations.

## Implementation Rules

- Keep the shell authoritative for top-level navigation, page framing, responsive layout policy, and shell chrome.
- Keep the shell client behavior narrow: it may hydrate, enhance, and coordinate shell-owned controls, but it should not become a second application state store.
- Treat Home, Effects, Palettes, Segments, Library, Settings, and Tools as shell-level information architecture, even if not every destination occupies a mobile bottom-nav slot.
- Keep mobile navigation compact and use a shell-owned More surface for lower-frequency destinations such as Palettes, Settings, or Tools.
- Keep runtime-facing composite availability in the main shell UX, but keep composite editor entry points visually and navigationally separate under Tools.
- Align all shell hydration with the ownership model in `docs/usage/app-state-ownership.md`; shell state is a projection of backend-owned runtime state.

## Phase A - Shell IA And Navigation Policy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SHX-01 | done | Freeze the shell-owned top-level destination map | none | The shell documents and implements one stable destination map covering Home, Effects, Palettes, Segments, Library, Settings, and Tools |
| SHX-02 | done | Define mobile bottom-nav versus More-surface rules for the destination map | SHX-01 | The shell has one documented and implemented policy for which destinations appear in phone bottom navigation and which route through More |
| SHX-03 | done | Update generated navigation metadata and shell page policy to reflect the new IA | SHX-01, SHX-02 | Shell-owned navigation generation and page policy expose the intended destination hierarchy without handing route ownership to modules |

## Phase B - Header, Global Controls, And Status Surfaces

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SHX-04 | done | Implement the shell header with device identity, connection state, runtime health, and notifications region | SHX-03 | The shell renders a compact header that can hydrate from runtime status and shell notifications without page-specific duplication |
| SHX-05 | done | Implement the shell-owned global control strip for power, brightness, and current scope summary | SHX-03 | Primary control pages render the shared control strip with shell-owned behaviors and page-aware scope summary presentation |
| SHX-06 | done | Implement the shell-owned override or conflict banner region | SHX-04 | Override and control-authority state render in a dedicated shell status region instead of page-local warning text |
| SHX-07 | done | Implement shell notifications and post-command feedback presentation | SHX-04 | The shell exposes a consistent notifications surface for command failures, transient feedback, and stale-data warnings |

## Phase C - Responsive Layout And Mobile Interaction

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SHX-08 | done | Update the desktop and tablet shell chrome to support the new left-rail and sticky-status behavior | SHX-03, SHX-04, SHX-05, SHX-06 | Larger breakpoints use the intended shell rail and sticky chrome model without page-specific layout hacks |
| SHX-09 | done | Implement the mobile More surface for Palettes, Settings, and Tools | SHX-02, SHX-03 | Phone layouts expose a shell-owned More surface with correct active-state, open-close, focus, and route behavior |
| SHX-10 | done | Implement responsive shell behavior for coarse mobile status versus richer desktop summaries | SHX-04, SHX-05, SHX-08, SHX-09 | The shell exposes the intended breakpoint-aware status density, keeping mobile chrome compact while preserving richer desktop context |

## Phase D - Shell Hydration And Backend Integration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SHX-11 | done | Hydrate shell chrome from `home.overview.get` or the finalized shell overview source | SHX-04, SHX-05, SHX-06 | The shell can populate header, control strip, and shell status regions from one compact overview read rather than stitched page-local requests |
| SHX-12 | done | Hydrate shell override surfaces from explicit diagnostics reads | SHX-06, SHX-11 | The shell can render control-authority and override messaging from a dedicated diagnostics contract |
| SHX-13 | todo | Implement capability-aware shell routing for palette curation and composite editor separation | SHX-03, SHX-09, SHX-11 | The shell can show runtime-facing composite access in the core UX while routing the separate composite editor only through Tools when available |

## Phase E - Shell-Owned Home Framing Support

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SHX-14 | todo | Define shell-owned slots and layout regions required by the new Home page | SHX-03, SHX-10 | The shell exposes stable Home framing slots for hero, active summary, curated launch slices, and attention surfaces without baking page business logic into the shell runtime |
| SHX-15 | todo | Implement shell support for Home quick actions that route into Effects, Palettes, Segments, Library, Settings, and Tools | SHX-11, SHX-14 | Home can trigger shell-owned navigation and shell-owned global actions without page-local reinvention of routing or global controls |

## Phase F - Compact Shell Behavior And Empty-State Policy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SHX-16 | done | Define compact-shell requirements for consolidating status, notifications, and global controls into one low-chrome control strip | SHX-04, SHX-05, SHX-07, SHX-10, SHX-11 | The implemented shell keeps brand and navigation affordances in the header while moving device identity, connection status, runtime health, authority state, scope summary, global controls, and shell notifications into `picoled-shell__control-strip`, and leaves derived scope or control copy browser-owned rather than introducing backend-only projection fields |
| SHX-17 | done | Consolidate low-priority shell chrome into `picoled-shell__control-strip` so local-control state and notifications consume less space | SHX-16 | The shell removes the standalone header-main status section and header notifications section, keeps device identity, connection or runtime state, Local Control Active state, and shell notifications inside `picoled-shell__control-strip` with compact visual treatment, and removes the superfluous `picoled-shell__control-group picoled-shell__control-group--summary` block |
| SHX-18 | done | Normalize compact control-strip affordances for primary actions | SHX-16, SHX-17 | The global power toggle uses an icon-first power treatment with short state labels and accessible browser-owned aria labels so compact-shell controls stay recognizable without verbose chrome |
| SHX-19 | done | Define empty-state presentation rules for shell notifications, override messaging, and scope summary surfaces | SHX-06, SHX-07, SHX-16, SHX-17 | Shell notifications collapse entirely when absent, the compact strip no longer reserves placeholder labels for empty notification or scope surfaces, and the override banner hides empty detail copy while still surfacing active diagnostics when present |
| SHX-20 | done | Verify existing and deferred backend reads are sufficient for compact shell behavior without adding shell-specific backend projections | SHX-11, SHX-12, SHX-13, SHX-16, SHX-19 | The landed compact shell continues to compose browser-owned strip state from the existing runtime-status, global-light, and diagnostics-derived reads, and no new shell-only backend projection was required for Phase F |

## Phase G - Hardening And Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SHX-21 | todo | Add tests for shell navigation, More behavior, shell hydration, and responsive chrome | SHX-08, SHX-09, SHX-10, SHX-11, SHX-12, SHX-13, SHX-20 | Tests cover breakpoint policy, active-state rendering, shell hydration paths, compact-shell collapse rules, compact control-strip icon affordances, and the separation between runtime composite access and editor Tools routing |
| SHX-22 | todo | Update shell architecture and usage docs after the new UX framing lands | SHX-21 | The docs describe the implemented shell-owned navigation, chrome, responsive behavior, compact-shell policies, compact control-strip affordances, and capability-aware routing rather than only the target proposal |

## Suggested Execution Order

1. Freeze the shell destination map before changing shell markup or runtime behavior.
2. Land header, control strip, override, and notifications regions before building page-specific UX on top of them.
3. Land mobile More behavior before trying to finalize the Palettes and Tools routing model.
4. Hydrate the shell from aggregate backend reads before page implementations depend on stitched shell state.
5. Define compact-shell behavior and empty-state collapse rules in the shell once hydration inputs are stable.
6. Finish with tests and docs so the shell contract is stable for page work.

## Backlog Cross-References

- Backend work: `docs/backlog/task-lists/004-backend-ux-support-backlog.md`
- Core frontend work: `docs/backlog/task-lists/006-web-frontend-core-app-backlog.md`
- Simplification follow-up: `docs/backlog/task-lists/007-shell-ux-simplification-backlog.md`
