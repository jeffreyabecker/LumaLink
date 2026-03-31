# PicoLED UX Backend Support Backlog

Purpose: implement the backend contracts, read models, msgbus registrations, and transport bindings required to support the UX proposed in `docs/usage/web-landing-page-ux-recommendations.md`.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/web-landing-page-ux-recommendations.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/cqrs-contract-boundaries.md`
- `docs/usage/msgbus-implementation-task-rules.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`

## Current Audit Summary

The current control surface already exposes useful baseline contracts, but the proposed shell and page map still rely on too much client stitching.

- Runtime health reads already exist and are sufficient for a basic shell header.
- Effect and palette catalogs already exist as read-only baseline catalog surfaces.
- Preset-backed composite entry storage already exists and is sufficient as a persistence seam for saved composite values.
- Per-segment reads exist, but aggregate reads required by Home, Segments, and shell chrome are still incomplete.
- Explicit global read models for power and brightness are still missing or too weak for shell-owned controls.
- Override and conflict diagnostics are not yet exposed as a dedicated user-facing projection.
- Palette launching and one-color palette fast-path flows are not yet modeled as first-class commands.
- Composite runtime entries can be persisted today, but runtime-facing launch metadata is still stitched client-side rather than exposed as a stable UX-facing contract.

## Scope

This backlog owns:

- shell-facing aggregate reads,
- palette and one-color launch commands,
- runtime-facing composite launch projections,
- module or capability discovery reads needed by shell routing,
- msgbus registrations and JSON bindings required to expose the new UX contracts,
- HTTP adapter exposure for the finalized new-path contracts.

This backlog does not own:

- shell layout, navigation, or browser-side interaction,
- page markup or `web_frontend` implementation,
- advanced composite authoring UX,
- unrelated migration of legacy `src/control/` paths.

## Implementation Rules

- Follow `docs/usage/msgbus-implementation-task-rules.md` for all new `src/msgbus/` work.
- Treat `src/msgbus/` as the in-bounds seam for new UX-facing contracts; do not add fresh work under the legacy `src/control/` tree.
- Keep read models transport-light and shell-oriented. Do not expose full internal runtime state when a compact UX-facing projection is sufficient.
- Keep ownership aligned with `docs/usage/app-state-ownership.md`: read models are projections, not new writable sources of truth.
- Keep palette launch contracts explicit rather than encoding palette apply semantics indirectly through effect or segment mutation side effects.
- Treat composite runtime launch support as part of the main `web_frontend` UX contract, but keep composite editor capabilities separate from the everyday shell-facing runtime surface.

## Phase A - Contract Definition And Ownership Boundaries

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-01 | todo | Define the shell-facing `home.overview.get` contract | none | The repo documents one compact overview payload that covers shell header state, global light state, override summary, aggregate segment summaries, curated launch slices, and capability hints without degenerating into a full state dump |
| UXB-02 | todo | Define explicit global-light read semantics for shell-owned power and brightness controls | UXB-01 | The repo defines stable read and write ownership for global power, global brightness, and any retained global transition semantics |
| UXB-03 | todo | Define an explicit override and conflict diagnostics projection | UXB-01 | The repo defines one dedicated diagnostics payload for user-visible override state, control authority, source tagging, and explanatory reasons |
| UXB-04 | todo | Define the palette-launch command contract, including one-color palette fast path | UXB-01, UXB-02 | The repo defines an explicit target-aware palette apply command and a direct one-color palette launch path or equivalent normalized command |
| UXB-05 | todo | Define the runtime-facing composite launch projection and its ownership boundary | UXB-01 | The repo defines how saved composite runtime entries appear in UX-facing reads without exposing editor-only validation or raw authoring concerns |
| UXB-06 | todo | Define capability-discovery fields required by shell routing and Tools separation | UXB-01, UXB-05 | The repo defines how the shell can discover support for palette curation, composite runtime, and composite editor availability without confusing runtime and editor ownership |

## Phase B - Aggregate Read Models And Message Registrations

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-07 | todo | Implement `home.overview.get` msgbus contract and registration | UXB-01, UXB-02, UXB-03, UXB-05, UXB-06 | A new msgbus contract and registration return the documented shell-facing overview payload using in-bounds free codec helpers and direct handler registration |
| UXB-08 | todo | Implement aggregate segment-summary reads for Home and Segments | UXB-01, UXB-07 | The backend can return compact active segment summaries without forcing the frontend to enumerate and stitch individual segment queries |
| UXB-09 | todo | Implement active palette summary projection in aggregate reads | UXB-01, UXB-04, UXB-08 | Aggregate reads expose summary-ready palette labels or identifiers needed by Home, Segments, and Palettes |
| UXB-10 | todo | Implement composite runtime launch projection in UX-facing reads | UXB-05, UXB-07 | Home or library-facing reads can expose saved composite runtime items as first-class playable entries with stable display metadata |
| UXB-11 | todo | Implement capability-discovery read or fold capability hints into overview payloads | UXB-06, UXB-07 | The shell can discover which runtime-facing UX features are present, including palette curation and separate composite editor availability |

## Phase C - Global Controls, Palette Launch, And Diagnostics Commands

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-12 | todo | Implement global-light state read contract and JSON binding | UXB-02 | The backend exposes a stable new-path read for current global light state suitable for shell hydration |
| UXB-13 | todo | Implement explicit global brightness write contract if not covered by the global-light command shape | UXB-02, UXB-12 | Brightness can be changed through one clear UX-facing command path with documented ownership and validation |
| UXB-14 | todo | Implement override diagnostics msgbus contract and binding | UXB-03 | The backend exposes one user-facing diagnostics projection for override state, source tagging, and explanatory reasons |
| UXB-15 | todo | Implement palette apply command with target-aware validation | UXB-04, UXB-08 | The backend can apply a palette to the current target or requested scope through one explicit command path with clear validation errors |
| UXB-16 | todo | Implement one-color palette fast-path command or normalized equivalent | UXB-04, UXB-15 | A color-picker flow can apply a one-color palette without requiring the frontend to synthesize undocumented palette-write side effects |

## Phase D - Transport Exposure And Discovery

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-17 | todo | Expose the new overview, diagnostics, and palette-launch contracts through HTTP bindings | UXB-07, UXB-12, UXB-14, UXB-15, UXB-16 | The HTTP adapter exposes the new UX contracts with stable request or response shapes and generated discovery/catalog visibility |
| UXB-18 | todo | Add the new contracts to generated client discovery surfaces | UXB-17 | Generated API manifests or equivalent client discovery surfaces include the new overview, palette, diagnostics, and capability contracts |
| UXB-19 | todo | Verify route and binding naming against the shell IA and top-level page model | UXB-17, UXB-18 | HTTP and catalog naming stays coherent with the intended Home, Effects, Palettes, Segments, Library, Settings, and Tools UX model |

## Phase E - Freshness And Delivery Hardening

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-20 | todo | Define the first-pass freshness strategy for shell and page hydration | UXB-07, UXB-14, UXB-17 | The docs and backend define whether the first rollout uses polling, targeted refresh, or a minimal event feed before a richer subscription model exists |
| UXB-21 | todo | Add native or integration tests for overview, diagnostics, palette apply, and capability discovery contracts | UXB-07, UXB-12, UXB-14, UXB-15, UXB-16, UXB-17 | Tests cover success, validation failure, and representative override or capability cases for the new UX-facing contracts |
| UXB-22 | todo | Update architecture and usage docs after the contracts land | UXB-17, UXB-20, UXB-21 | The docs describe the implemented ownership boundaries, contract ids, and transport surfaces instead of only the proposed UX target |

## Suggested Execution Order

1. Define overview, diagnostics, palette-launch, and composite-runtime contract shapes before writing handlers.
2. Land aggregate reads before adding more browser-side UX logic.
3. Land palette apply and one-color commands before the Palettes page or Home fast-path depends on them.
4. Keep capability discovery explicit so the shell can separate runtime features from advanced editor tooling.
5. Expose bindings and generated discovery only after the msgbus contracts and tests are stable.

## Backlog Cross-References

- Shell work: `docs/backlog/task-lists/005-web-shell-ux-implementation-backlog.md`
- Core frontend work: `docs/backlog/task-lists/006-web-frontend-core-app-backlog.md`
