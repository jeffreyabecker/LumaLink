# Msgbus Transport Bindings

## Status

This document is historical.

The transport-binding metadata and built-in control-catalog model described here were removed during the control-plane reset. They are not part of the current production architecture.

## Current Direction

- HTTP routes are owned explicitly by the HTTP layer rather than projected from runtime transport-binding metadata.
- Browser code depends on checked-in HTTP API contracts instead of a runtime control catalog.
- Any future discovery or transport-exposure metadata should be introduced only by a separate replacement backlog with its own current-state documentation.

## Active References

- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`

Treat any remaining references to `transportBindings`, `ControlCatalogSnapshot`, or related vocabulary as archival context, not as instructions for new code.
