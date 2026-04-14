# Web UX Backend Contracts

## Purpose

This note defines the backend contract model that supports the shell and page hydration flows proposed in [web-landing-page-ux-recommendations.md](./web-landing-page-ux-recommendations.md) without turning the backend into a browser-specific workflow engine.

It exists to settle the Phase A decisions in [004-backend-ux-support-backlog.md](../backlog/task-lists/004-backend-ux-support-backlog.md) before new control-side backend reads or handlers are added.

This document complements:

- [app-state-ownership.md](./app-state-ownership.md)
- [cqrs-contract-boundaries.md](./cqrs-contract-boundaries.md)
- [web-landing-page-ux-recommendations.md](./web-landing-page-ux-recommendations.md)
- [07-web-and-http.md](../vision-plan/07-web-and-http.md)
- [08-control-interfaces.md](../vision-plan/08-control-interfaces.md)

## Contract Goals

- Keep shell hydration compact and projection-oriented.
- Keep `RenderingManager` as the authoritative control-side owner for committed render intent.
- Keep `RenderPipeline` and output buses as the render-side application seam rather than the UX contract surface.
- Keep global brightness immediate and outside any buffered render-edit apply flow.
- Keep Scene launch support in the everyday UX surface while leaving raw Scene-spec authoring concerns out of runtime-facing reads.

## Non-Goals

- This document does not define browser layouts, page composition, or frontend state containers.
- This document does not require per-client draft sessions or transport-specific behavior.
- This document does not expose full configured render state or render-runtime internals to the shell.

## 1. Shell Overview Contract

Current implementation note:

- Do not add a dedicated `home.overview.get` backend read while the shell can compose the required shared-chrome projection from existing reads.
- The current shell overview source is a frontend-owned projection built from `/api/system/runtime` and `/api/system/global-light`.
- Keep the shape of that shell overview source aligned with the compact model below so a later backend aggregation pass stays optional rather than mandatory.
- The compact control strip now derives device identity from browser context, scope summary from shell page metadata, control status from `globalLight`, authority state from diagnostics summary, and shell notifications from partial-hydration or control-update outcomes without introducing shell-only backend fields.
- Phase C keeps that frontend-owned composition path. The repo should not add a dedicated compact status read until the existing runtime and global-light reads can no longer support healthy-state collapse plus stale-state escalation.
- First-pass freshness now uses short-lived cached global-light bootstrap data, targeted refresh after local writes, and lightweight polling while the shell is active.
- The same composed status and global-light projection now drives both the desktop control strip and the compact dock panels, so no dock-specific backend read is required.

The shell should hydrate from one compact overview read:

- Message id: `home.overview.get`
- Intended role: first-pass shell hydration and lightweight refresh for Home and shared chrome
- Shape rule: the payload is a curated projection, not a full dump of outputs, segments, render stages, or module internals

Required top-level fields:

| Field | Purpose |
|---|---|
| `schemaVersion` | Read-model version |
| `stateVersion` | Version of the committed control-side state that produced the projection |
| `runtime` | Shell header status derived from runtime health |
| `globalLight` | Stable global power and brightness projection |
| `overrideSummary` | Compact shell banner projection |
| `segments` | Aggregate segment summary rollup plus compact active items |
| `launches` | Curated runtime launch slices for Home |
| `capabilities` | Shell routing and feature-presence hints |

Recommended payload shape:

```json
{
  "schemaVersion": 1,
  "stateVersion": 42,
  "runtime": {
    "lifecycleState": "Running",
    "ready": true,
    "degraded": false,
    "degradedReasons": []
  },
  "globalLight": {
    "power": "on",
    "brightness": 196,
    "brightnessRange": {
      "min": 0,
      "max": 255
    }
  },
  "overrideSummary": {
    "active": false,
    "authority": "local",
    "summary": "Local control active"
  },
  "segments": {
    "totalCount": 4,
    "activeCount": 3,
    "externalCount": 1,
    "items": [
      {
        "segmentKey": "main",
        "title": "Main",
        "renderMode": "effect",
        "displayLabel": "Fire",
        "paletteLabel": "Aurora",
        "controlState": "local"
      }
    ]
  },
  "launches": {
    "effects": [],
    "palettes": [],
    "scenes": []
  },
  "capabilities": {
    "paletteCuration": true,
    "scenes": true,
    "bufferedRenderApply": true,
    "tools": []
  }
}
```

Rules:

- `runtime` should stay aligned with the existing runtime-status projection instead of inventing a second health model.
- `segments.items` should contain only summary-ready entries needed for Home and shell decisions.
- `launches` should expose only launchable runtime items, not editor definitions or raw persisted documents.
- `capabilities` should answer routing questions directly so the shell does not infer feature presence from unrelated module metadata.
- Compact-shell display labels such as control-strip scope copy, icon-button aria labels, and partial-hydration notifications remain browser-owned composition concerns unless a future backend read adds genuinely new information.
- Healthy-state collapse remains browser-owned composition. Existing reads are sufficient as long as the shell can collapse healthy state into one summary, expand exceptional states clearly, and mark stale refresh failures explicitly.

## 2. Global Light Semantics

The UX-facing global light model is a LumaLink control contract above the output-bus seam.

Ownership:

- `RenderingManager` owns committed global power and committed global brightness intent on the control side.
- `RenderPipeline` and output buses own render-side application of those committed values.
- `IPixelBus::brightness()` and `IPixelBus::setBrightness(...)` are implementation aids for the render or output layer and are not themselves the UX contract.

Required UX-facing contracts:

- Read: `GET /api/system/global-light`
- Power write: keep the existing power mutation path, with the long-term target of returning the same read-model shape as the read contract.
- Brightness write: `system.global-brightness.set`

Required read-model fields:

| Field | Meaning |
|---|---|
| `schemaVersion` | Read-model version |
| `stateVersion` | Version of the authoritative committed control-side light state |
| `power` | `on` or `off` |
| `brightness` | Integer brightness value in the device-global range |
| `brightnessRange` | Explicit min and max supported by the contract |
| `transitionMs` | Optional retained global transition intent if LumaLink preserves one global transition setting |

Rules:

- Global brightness is immediate. It does not require a render draft, an apply call, or a browser-owned commit boundary.
- Shell hydration must read brightness from the authoritative LumaLink layer even if the final applied value is delegated to bus-level brightness storage.
- Brightness validation stays integer-domain and device-global.
- Power and brightness remain device-wide controls, not segment-scoped edits.

## 3. Override And Conflict Diagnostics

Current implementation note:

- Do not add a dedicated `system.override-diagnostics.get` backend read while the shell banner can be driven from existing diagnostics inputs.
- The current shell diagnostics projection is frontend-owned and derives banner state from `/api/system/runtime` degraded reasons plus availability of `/api/system/global-light`.
- If a later backend diagnostics read is introduced, it should only replace this frontend composition when it adds non-duplicative information.
- The shared shell now uses that same diagnostics summary as the always-visible authority pill inside the compact control strip while reserving the separate override banner for active detailed messaging.

The shell needs one explicit diagnostics projection instead of inferring override state from unrelated command failures.

- Message id: `system.override-diagnostics.get`
- Intended role: drive the shared override banner, attention region, and explanatory detail surfaces

Required payload fields:

| Field | Purpose |
|---|---|
| `schemaVersion` | Read-model version |
| `stateVersion` | Version of the observed control authority state |
| `active` | Whether any override or conflict is currently affecting local control |
| `authority` | `local`, `external`, or another stable authority classification chosen by the implementation |
| `sources` | Compact source tags such as `ddp`, `serial`, `scene-runtime`, or `module:<id>` |
| `reasons` | User-readable short explanations |
| `affectedScopes` | Which scopes are impacted, such as `global` or `segment:<key>` |
| `localWritesAllowed` | Whether LumaLink will currently accept local UX mutations |

Rules:

- This projection is user-facing, not a raw dump of arbitration internals.
- `home.overview.get` should carry only a compact `overrideSummary`; detailed reasons belong here.
- Source tags should stay stable enough for frontend copy and diagnostics filtering.

## 4. Buffered Render Edit Model

LumaLink chooses the buffered draft model for apply-driven rendering edits.

Chosen model:

- `RenderingManager` owns one optional in-RAM render-edit draft.
- The draft is seeded from the currently committed configured render state when the first draft mutation is accepted.
- Draft mutations change only the draft.
- `apply` commits the draft into the authoritative configured render state, persists the committed result, and publishes one ordered render-command batch.
- `discard` deletes the draft without changing committed state.

This is intentionally not the mutate-then-defer-flush model.

Reason:

- The committed configured render state must remain the one persisted truth.
- A buffered draft avoids ambiguous "saved but not applied" behavior.
- The render queue contract already expects committed changes to publish an ordered batch at a boundary; a draft model matches that handoff cleanly.

Required rules for the draft model:

- Draft state is RAM-only and never persisted.
- Draft state is process-global, owner-global state rather than a transport-specific browser session.
- Draft state is cleared on restart, cold boot, and explicit discard.
- If committed state changes through a non-draft path while a draft exists, LumaLink should reject the conflicting draft mutation or require the draft to be discarded before continuing.
- Global brightness is excluded from this model and remains on its own immediate contract path.
- Existing rendering read contracts continue to report committed state rather than the staged working copy.

Message-id guidance:

- Existing rendering mutation contracts remain the staging write path for firmware-internal effect, palette, and other granular render-state edits, plus any future dedicated creative-assignment surface that chooses buffered apply.
- Provide one explicit apply command and one explicit discard command.
- Existing rendering read contracts remain committed-state queries; client-side editors own their local working copy view until apply.

Topology exception:

- Outputs and Segments settings pages are definition-first surfaces, not render-intent editors.
- Topology writes such as `POST /api/rendering/outputs`, `DELETE /api/rendering/outputs/{outputKey}`, `POST /api/rendering/segment-definitions`, and `DELETE /api/rendering/segment-definitions/{segmentKey}` mutate committed descriptor state directly.
- Segment home-screen visibility is definition-owned `segment.curated` metadata and travels with normal segment-definition CRUD rather than with render-state-record existence.
- If a stale render draft exists when one of those topology writes is accepted, the backend should discard the stale draft deterministically and continue the topology mutation instead of returning a draft-driven `409` conflict.

## 5. Scene Launch Summary Projection

Scene launch support belongs in the normal UX-facing runtime surface.

The Scene launch projection should expose only launch-ready summary metadata:

| Field | Purpose |
|---|---|
| `sceneId` | Stable runtime-facing identifier |
| `title` | Primary display label |
| `subtitle` | Optional short secondary label |
| `sourcePresetKey` | Stable link back to the persisted preset entry when needed |
| `tags` | Optional shell-facing categorization tags |
| `available` | Whether the item is currently launchable in this build/runtime |

Rules:

- This projection is for launch and browsing, not raw Scene authoring.
- Do not expose editor-only validation state, raw Scene documents, or transport-specific launch affordances.
- Applying a Scene remains an ordinary rendering mutation path rather than a dedicated Scene-only launch RPC.

## 6. Capability Discovery

The shell needs explicit capability fields so routing and page promotion do not depend on guesswork.

Minimum required capability hints:

| Field | Meaning |
|---|---|
| `paletteCuration` | Curated palette runtime slices are available |
| `scenes` | Runtime-facing Scene launch and management entries are available |

## 7. Segment Catalog And Active-Set Semantics

Phase F chooses sparse active-set semantics for segments.

Ownership rules:

- `rendering/segments.msgpack` is the catalog of possible segments.
- `rendering/render-state.msgpack` is the active render-state set only.
- If a segment definition exists but no configured render-state entry exists for that key, the segment is inactive rather than implicitly active with defaults.
- Aggregate reads now expose both sides of that split: `rendering.segment-states.get` returns the committed active render-state set only, while `rendering.segments.overview.get` returns segment catalog entries annotated with active or inactive status and an optional committed active-state snapshot.

Mutation rules:

- `rendering.segment-state.upsert` activates a catalog-backed segment by creating or replacing its configured state entry.
- `rendering.segment-state.remove` deactivates a segment by removing its configured state entry while preserving the segment definition.
- `rendering.segment-enabled.set` remains the one lightweight public activation toggle for settings-page use.
- Segment-state mutations that update palette, render mode, or effect stages are retained for firmware-internal or tightly controlled flows and should not be treated as the normal browser settings-page workflow.
- The first activation path may be surfaced in the UX as "add to active render state" from the segment library. That activation should seed the default configured segment-state baseline so the segment is immediately renderable without requiring a separate bootstrap command.
- That default activation baseline is `enabled = true` and `renderMode = effect` with the existing runtime fallback palette or effect resolution remaining authoritative until the user chooses explicit palette or effect settings.

Output-add rule:

- `POST /api/rendering/outputs` automatically creates a matching segment definition for the new output and seeds one default configured segment-state entry with `enabled = false`.
- That automatic seed keeps the output discoverable to the UX without treating the new segment as actively rendering.

Delete rule:

- Deleting a segment definition removes the catalog entry and also removes any active configured state for that same segment key.
- Deleting an output removes the output descriptor and cascades descriptor and active-state cleanup for any mapped auto-seeded or user-authored segment definitions bound to that output.

Settings-page rule:

- The Segments settings page stays topology-and-curation only: segment identity, runs, `segment.curated`, and committed activation.
- Creative assignment flows that eventually use Scene apply belong on a dedicated creative-control surface rather than on the Segments settings page.
| `bufferedRenderApply` | Draft-plus-apply editing is supported |
| `tools` | Stable shell-facing tool identifiers that may appear under Tools or More |

Rules:

- Runtime features and editor features must be separate fields.
- Capability hints may be folded into `home.overview.get` for first-pass hydration.
- A later dedicated discovery read is allowed if the overview payload becomes too dense, but the meaning of these fields should stay the same.

## 7. Naming Decisions For The Next Implementation Phase

The following ids are the intended stable names for the next implementation phase:

- `home.overview.get`
- `GET /api/system/global-light`
- `system.global-brightness.set`
- `system.override-diagnostics.get`
- `rendering.apply`
- `rendering.discard`

Existing mutations such as `system.global-light-state.set` may remain as transition-era contracts, but new shell hydration and new UX-facing implementation work should target the ids above.
