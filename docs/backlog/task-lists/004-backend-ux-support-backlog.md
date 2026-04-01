# PicoLED UX Backend Support Backlog

Purpose: implement the backend read models, message-bus contracts, and rendering-manager control semantics required to support the UX proposed in `docs/usage/web-landing-page-ux-recommendations.md` without over-specializing the backend for client launch workflows.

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
- Explicit global read models for power and brightness are still missing or too weak for shell-owned controls, even though LumaWave is gaining `IPixelBus` brightness accessors through `setBrightness(TColor::ComponentType)` and `brightness()`.
- Override and conflict diagnostics are not yet exposed as a dedicated user-facing projection.
- The client is still expected to compose effect, palette, and composite changes through the rendering-manager API, but the backend does not yet define a required staged-then-apply boundary to keep those mutations from chattering directly into the render pipeline.
- That staged model should not be interpreted as a second persisted state tier. The repo still needs one clear answer for whether staged edits live only in a buffered draft until apply, or whether committed configured state is mutated immediately and only render-pipeline flush is deferred.
- Global brightness should not be folded into that staged rendering-manager mutation flow; it needs its own immediate control path and render-side handoff.
- Composite runtime entries can be persisted today, but runtime-facing summary metadata is still stitched client-side rather than exposed as a stable UX-facing read model.

## Scope

This backlog owns:

- shell-facing aggregate reads,
- rendering-manager staging and apply semantics needed by the UX,
- runtime-facing composite launch projections,
- module or capability discovery reads needed by shell routing,
- msgbus registrations and JSON bindings required to expose the new UX contracts,
- unified registry-driven HTTP exposure for the finalized new-path contracts.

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
- Do not add special backend launch commands for palettes or composite runtime actions when ordinary rendering-manager mutations are sufficient.
- Require staged rendering-manager mutations to commit through one explicit apply boundary so client-driven effect, palette, or composite changes do not cause avoidable render-pipeline chatter.
- Do not introduce a second persisted "staged render state" model. If backend-side staging exists, it should be an explicit buffered draft or transaction-like working set in RAM, not a new persisted truth alongside committed configured state.
- Keep global brightness outside the staged rendering-manager apply architecture. Brightness changes should use their own immediate control contract and immediate render-side update path.
- Treat the new LumaWave `IPixelBus` brightness getter and setter seam as an implementation aid for backend ownership, not as the UX contract itself; PicoLED still needs one stable global brightness read or write model above the bus layer.
- Treat composite runtime launch support as part of the main `web_frontend` UX contract, but keep composite editor capabilities separate from the everyday shell-facing runtime surface.
- If the Segments UX needs a catalog of possible segments separate from the currently active render set, treat segment definitions as catalog data and configured render state as the active-set surface rather than auto-materializing default state entries for every catalog item.

## Phase A - Contract Definition And Ownership Boundaries

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-01 | done | Define the shell-facing `home.overview.get` contract | none | The repo documents one compact overview payload that covers shell header state, global light state, override summary, aggregate segment summaries, curated launch slices, and capability hints without degenerating into a full state dump |
| UXB-02 | done | Define explicit global-light read semantics for shell-owned power and brightness controls | UXB-01 | The repo defines stable read and write ownership for global power, global brightness, and any retained global transition semantics, including how the PicoLED control surface maps onto the lower-level `IPixelBus` brightness getter or setter seam where appropriate and how global brightness stays outside staged rendering-manager apply |
| UXB-03 | done | Define an explicit override and conflict diagnostics projection | UXB-01 | The repo defines one dedicated diagnostics payload for user-visible override state, control authority, source tagging, and explanatory reasons |
| UXB-04 | done | Define required staged-mutation and explicit apply semantics for rendering-manager UX flows | UXB-01, UXB-02 | The repo defines how client-driven effect, palette, and composite mutations can be staged through rendering-manager-facing commands and committed only when an explicit apply call is issued, while explicitly excluding global brightness from that staged path and avoiding a second persisted staged-state model |
| UXB-04A | done | Choose the control-side staging model for apply-driven rendering edits | UXB-04 | The repo explicitly chooses between a buffered begin-or-commit style draft model and a mutate-then-defer-flush model, and documents why the chosen model does not create ambiguous persisted versus applied truth |
| UXB-05 | done | Define the runtime-facing composite summary projection and its ownership boundary | UXB-01 | The repo defines how saved composite runtime entries appear in UX-facing reads without exposing editor-only validation or raw authoring concerns or requiring a dedicated composite-launch command |
| UXB-06 | done | Define capability-discovery fields required by shell routing and Tools separation | UXB-01, UXB-05 | The repo defines how the shell can discover support for palette curation, composite runtime, and composite editor availability without confusing runtime and editor ownership |

## Phase B - Aggregate Read Models And Message Registrations

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-07 | todo | Implement `home.overview.get` msgbus contract and registration | UXB-01, UXB-02, UXB-03, UXB-05, UXB-06 | A new msgbus contract and registration return the documented shell-facing overview payload using in-bounds free codec helpers and direct handler registration |
| UXB-07 | deferred | Defer implementing `home.overview.get` msgbus contract; reuse existing per-segment reads and client aggregation | runtime health reads, per-segment reads, effect/palette catalogs | The shell should compose the overview from existing per-segment reads, runtime health, and catalog surfaces; no new msgbus contract required. |
| UXB-08 | deferred | Defer aggregate segment-summary reads for Home and Segments; reuse per-segment reads | per-segment reads | Use existing per-segment reads to build compact active segment summaries; no aggregate-specific read required. |
| UXB-09 | deferred | Defer active palette summary projection — reuse palette/effect catalogs | effect/palette catalogs | Active palette summaries are available from the existing palette/effect catalogs; fold summary metadata into existing responses instead of adding a new projection. |
| UXB-10 | deferred | Defer composite runtime summary projection — reuse saved composite storage | composite storage/read APIs | Saved composite runtime entries already expose metadata suitable for UX summaries; reuse that storage instead of adding a new runtime projection. |
| UXB-11 | deferred | Defer capability-discovery read; fold hints into existing overview payloads | UXB-06 (capability fields) | Capability discovery is defined by UXB-06 and can be folded into existing overview payloads; no separate read required. |

## Phase C - Global Controls, Rendering Apply, And Diagnostics Commands

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-12 | done | Implement global-light state read contract and JSON binding | UXB-02 | The backend exposes a stable new-path read for current global light state suitable for shell hydration, including brightness sourced consistently from the authoritative PicoLED layer even if that value is backed by `IPixelBus::brightness()` |
| UXB-13 | done | Implement explicit global brightness write contract outside staged rendering-manager apply | UXB-02, UXB-12 | Brightness can be changed through one clear UX-facing command path with documented ownership and validation, without requiring rendering-manager staging or an apply call |
| UXB-13A | done | Implement the immediate render-side handoff for committed global brightness changes | UXB-02, UXB-13 | Global brightness updates reach the render or output layer through one immediate handoff path, and the implementation can delegate to `IPixelBus::setBrightness(TColor::ComponentType)` where that is the correct output-layer application seam |
| UXB-14 | deferred | Implement override diagnostics msgbus contract and binding | UXB-03 | The backend exposes one user-facing diagnostics projection for override state, source tagging, and explanatory reasons |
| UXB-15 | done | Implement buffered rendering-manager mutation support behind the existing rendering mutation contracts | UXB-04, UXB-04A | Existing rendering mutation messages for effect, palette, and composite-style segment edits stage into a control-side buffered draft without immediately publishing to the render pipeline or persisting a second staged truth model |
| UXB-16 | done | Implement required explicit apply command for buffered rendering-manager mutations | UXB-04, UXB-04A, UXB-15 | Staged rendering changes do not reach committed configured state or the render pipeline until one explicit apply command is invoked, while existing rendering read contracts continue to report committed state |
| UXB-16A | done | Define and implement discard semantics for buffered rendering-manager edits | UXB-04A, UXB-15 | One explicit discard path clears the in-RAM draft, draft state is also cleared on restart or cold boot, and existing rendering read contracts remain committed-only rather than exposing the staged working copy |

## Phase D - Registry Exposure And Discovery

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-17 | deferred | No standalone Phase D registry task: overview and diagnostics registration should land in the owning handler slices | UXB-07, UXB-14 | The shared message-registry and HTTP binding path already expose contracts as soon as their owning msgbus handlers are registered, so no separate registry-only implementation step remains |
| UXB-18 | doing | Keep generated client discovery surfaces current with landed UX contracts | UXB-07, UXB-14 | Generated API manifests or equivalent client discovery surfaces already include landed global brightness and rendering apply or discard contracts, and should automatically pick up overview or diagnostics once those handlers exist and the catalog generator is refreshed |
| UXB-19 | deferred | Verify contract naming against the shell IA and top-level page model | UXB-17, UXB-18 | Message and HTTP naming stays coherent with the intended Home, Effects, Palettes, Segments, Library, Settings, and Tools UX model |

## Phase E - Freshness And Delivery Hardening

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-20 | todo | Define the first-pass freshness strategy for shell and page hydration | UXB-07, UXB-14, UXB-17 | The docs and backend define whether the first rollout uses polling, targeted refresh, or a minimal event feed before a richer subscription model exists |
| UXB-21 | todo | Add native or integration tests for overview, diagnostics, and remaining capability discovery contracts | UXB-07, UXB-14 | Tests cover success, validation failure, representative override cases, and any remaining overview or capability projection behavior not already covered by the landed global brightness, generated discovery refresh, and buffered rendering apply or discard tests |
| UXB-22 | todo | Update architecture and usage docs after the contracts land | UXB-17, UXB-20, UXB-21 | The docs describe the implemented ownership boundaries, contract ids, and transport surfaces instead of only the proposed UX target |

## Phase F - Segment Catalog And Sparse Active-Set Semantics

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| UXB-23 | todo | Define the ownership and contract semantics for segment catalog entries versus the active render set | UXB-04, UXB-04A | The docs explicitly define segment definitions as the catalog of possible segments, configured render state as the active render-set surface, and missing render state as meaning a segment is not currently active rather than meaning default active state |
| UXB-24 | todo | Remove RenderingManager normalization that auto-materializes default render state for catalog-only segments | UXB-23 | `RenderingManager::begin()` and catalog-management flows stop creating default configured segment entries for every defined segment, and startup preserves catalog-only segment definitions without implicitly activating them |
| UXB-24A | todo | Auto-create catalog and disabled segment state when `rendering.output.add` introduces a new output | UXB-23, UXB-24 | Handling `rendering.output.add` creates the corresponding segment definition automatically, creates a default segment-state entry for that segment with `enabled = false`, and keeps the new output discoverable without implicitly activating rendering |
| UXB-25 | todo | Align rendering mutation semantics with explicit activation and deactivation against the segment catalog | UXB-23, UXB-24 | `rendering.segment-state.upsert` and related staged mutations only operate on catalog-backed keys and define activation explicitly, `rendering.segment-state.remove` deactivates without deleting the catalog entry, and delete behavior for active catalog entries is documented and enforced consistently |
| UXB-26 | todo | Add tests and document publish or query behavior for sparse active-set semantics | UXB-24, UXB-25 | Tests cover startup, activation, deactivation, and catalog-only segment behavior, and the docs describe how full-state publication, committed reads, and buffered draft flows behave when only a subset of catalog entries are active |

## Suggested Execution Order

1. Define overview, diagnostics, buffered-apply, and composite-runtime summary contract shapes before writing handlers.
2. Land aggregate reads before adding more browser-side UX logic.
3. Land the immediate global brightness control path before shell-level brightness UX depends on it.
4. Choose and document the buffered staging model before implementing apply-driven editing flows.
5. Land buffered rendering mutations and the required apply boundary before the Palettes page or richer client-driven editing flows depend on them.
6. Keep capability discovery explicit so the shell can separate runtime features from advanced editor tooling.
7. Rely on the shared message-registry and HTTP binding path rather than adding bespoke transport exposure work.
8. Land the segment-catalog versus active-render-set semantics before the Segments UX depends on sparse activation or library-like segment browsing.

## Backlog Cross-References

- Shell work: `docs/backlog/task-lists/005-web-shell-ux-implementation-backlog.md`
- Core frontend work: `docs/backlog/task-lists/006-web-frontend-core-app-backlog.md`
