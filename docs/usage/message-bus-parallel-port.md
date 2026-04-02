# Message Bus Parallel Port

## Status

This document is retained as historical context only.

The planned `src/msgbus/` parallel-port runtime described here was removed by the Phase E control-plane reset. It is not part of the shipped architecture and should not be used as implementation guidance.

## Current Direction

- The repo no longer contains an active `src/msgbus/` runtime, control catalog, or serial-control transport.
- HTTP behavior should be expressed through explicit routes and checked-in API contracts rather than runtime-discovered transport metadata.
- Control-side ownership, mutation flow, and state boundaries are defined by the current command/query and service seams documented in the active architecture notes.

## Use Instead

- `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/usage/app-state-ownership.md`

If a future replacement backlog introduces a new unified control runtime, it should write new guidance from current requirements instead of reviving this archived plan.
