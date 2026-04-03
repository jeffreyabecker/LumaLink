# PicoLED Output Titles Backlog

Purpose: add a user-editable output title to the configured output definition and carry it through rendering ownership, persisted configuration, HTTP contracts, generated web API surfaces, and the Settings output-management UX without creating a second browser-owned source of truth.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/backlog/task-lists/006-web-frontend-core-app-backlog.md`

## Current Audit Summary

The current output flow already has one clear owner, but it treats the output key as both machine identity and user-facing label.

- `RenderingManager` owns configured outputs as descriptor state, and the output-management page is a browser-side projection over `/api/rendering/outputs` plus supporting reads.
- The current output definition flow is keyed by stable `outputKey` identity and already carries `type`, `length`, and optional `config` data through persistence, HTTP serialization, generated API manifests, and browser-side output editing.
- The output-management page currently falls back to machine-facing identifiers such as `outputKey`, `id`, `type`, or descriptor metadata when it needs something user-readable.
- Adding a title should preserve `outputKey` as the stable identity key while introducing a separate mutable human-facing label.
- The current automatic output-to-segment bridge creates an output-key-matched segment definition when a new output is added; that bridge may need explicit title seeding rules so the default companion segment does not silently diverge from the new output title semantics.

## Scope

This backlog owns:

- adding a user-editable title field to the configured output definition shape,
- updating output persistence and JSON codecs so the title round-trips through stored rendering configuration,
- updating HTTP read and mutation contracts so output titles are visible and writable through `/api/rendering/outputs`,
- updating generated web API consumers and output-management models to treat title as distinct from `outputKey`,
- updating the Settings output-management page to expose an editable title field and use it in user-facing summaries,
- adding tests and documentation for the new field and its ownership rules.

This backlog does not own:

- changing the stable identity semantics of `outputKey`,
- introducing browser-only output metadata stores,
- redefining segment titles beyond the explicit output-to-segment seeding rules required by this field,
- broader output-management service-layer refactors beyond the title flow itself.

## Implementation Rules

- Keep `outputKey` as the authoritative machine identity. Title is user-facing metadata, not a replacement key.
- Keep title on the backend-owned configured output definition rather than in browser-local state.
- Prefer one canonical field name across layers. Use `title` unless an existing boundary forces a compatibility alias.
- Preserve backward compatibility for stored outputs that do not yet have a title by deriving a sensible fallback from existing identity fields at read time where needed.
- If adding an output still auto-creates a companion segment definition, document and implement whether the seeded segment title should default from the output title, the output key, or a deterministic fallback when title is empty.
- Keep HTTP routes explicit and readable; do not add a special output-title-only endpoint when the field belongs on the existing output definition contract.
- Keep browser-side models explicit about the distinction between editable title, stable output key, descriptor type, and derived hardware availability.

## Backlog Items

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OT-01 | todo | Add title to the backend-owned output definition model | none | The canonical configured output definition type now carries a user-facing `title` field alongside stable `outputKey`, and existing callers compile against the updated model without treating title as identity |
| OT-02 | todo | Update persistence and output JSON codecs to round-trip title | OT-01 | Stored output definitions can serialize and deserialize `title`, and missing-title legacy data still loads with deterministic fallback behavior |
| OT-03 | todo | Flow title through rendering queries and mutation services | OT-01, OT-02 | The rendering read and mutation service path accepts, stores, and returns output titles as part of the standard output definition contract |
| OT-04 | todo | Expose title through HTTP and emitted OpenAPI contracts | OT-03 | `/api/rendering/outputs` and related item reads or writes include `title`, OpenAPI documents describe the field, and generated client manifests expose the updated payload shape |
| OT-05 | todo | Define companion segment title seeding rules for output adds | OT-03 | The automatic output-to-segment bridge has one documented rule for how a new output title influences the seeded segment definition title, including fallback behavior when no title is provided |
| OT-06 | todo | Update browser-side output models and services to treat title as editable metadata | OT-04 | Output-management model normalization, mutation payload building, and page-facing projections preserve separate `title` and `outputKey` semantics without collapsing them back together |
| OT-07 | todo | Add editable output title UX to the Settings output-management page | OT-06 | Users can view and edit an output title in the existing output-management flow, and user-facing summaries prefer title while still surfacing the underlying key where needed |
| OT-08 | todo | Extend tests and docs for output title ownership and fallbacks | OT-02, OT-04, OT-05, OT-07 | Native and web tests cover title read or write behavior, fallback behavior, and companion-segment expectations, and relevant docs describe title ownership and API semantics |

## Design Notes

Identity versus display:

- `outputKey` remains the stable identifier used in routes, references, and topology mappings.
- `title` is the human-facing display label shown in browser UX and read models.
- Empty or missing title should not invalidate an output definition if the rest of the definition is valid.

Compatibility expectations:

- Existing stored configurations without `title` must continue to load.
- Existing frontend code that currently formats labels from `outputKey` should migrate to `title ?? outputKey` semantics until the field is consistently present.
- Tests should cover both title-present and legacy title-missing payloads.

Companion segment seeding:

- When output creation auto-seeds a segment definition, the backlog should keep one explicit rule for the seeded segment title.
- The simplest acceptable rule is: use output title when present, otherwise fall back to `outputKey`.
- If a different rule is chosen during implementation, `docs/usage/app-state-ownership.md` must be updated in the same change.