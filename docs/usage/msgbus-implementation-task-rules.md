# Msgbus Implementation Task Rules

## Status

This file is retained only so older backlog and planning links still resolve.

The old `src/msgbus/` runtime and registration stack were removed in the control-plane reset. New implementation work should not target `src/msgbus/`, and these former authoring rules are no longer active guidance.

## Current Rule

- Do not add new code under `src/msgbus/`.
- Do not recreate the removed control catalog, JSON-envelope dispatcher, or registration helpers as compatibility layers.
- Express new control behavior through the current service, command/query, and explicit HTTP contract seams documented in the active architecture notes.

## Current References

- `docs/vision-plan/02-coding-guidelines.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/usage/app-state-ownership.md`
- `.github/copilot-instructions.md`

If a future replacement backlog establishes a new unified control-runtime design, it should author replacement task rules specific to that architecture.
