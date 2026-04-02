# First Removal Slice Update Checklist

Purpose: list the repo files and documentation that should be updated as part of the first removal slice so the serial teardown lands cleanly.

This note satisfies `RESET-12` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Code And Build Files

These are the primary repo updates expected in the first serial-removal slice:

- `modules/serial_control/**`
  Remove the serial-control module implementation and module metadata.

- `platformio.ini`
  Remove `modules/serial_control/firmware` from include paths.

- `pio/common.ini`
  Remove `-Imodules/serial_control/firmware` from shared build flags.

- generated or cached build metadata as needed
  Any regenerated build metadata that still references serial-control paths should be refreshed or removed as part of normal build-output cleanup.

## Test Files

Expected deletions or updates in the first slice:

- `test/test_native/test_a6_serial_stream_framer.cpp`
  Delete as old-runtime serial framing coverage.

- any serial-specific tests or helpers discovered during implementation
  Delete if they exist only to preserve the removed serial path.

## Documentation Files

These docs likely need updates because they still describe serial as active current architecture:

- `docs/vision-plan/08-control-interfaces.md`
  Remove or qualify language that presents `serial.control` as an active peer transport in the current architecture.

- `docs/vision-plan/09-build-system.md`
  Update module-removal guidance so serial is described as removed or optional historical context rather than an active built-in module expectation.

- `docs/vision-plan/01-project-structure.md`
  Update any structure examples that still present `serial_control/` as a current module after deletion.

- `docs/usage/app-state-ownership.md`
  Remove or revise ownership rows that describe `SerialControlModule` as active runtime state.

- `docs/usage/msgbus-transport-bindings.md`
  Remove or qualify `serial.control` as an active transport id in current architecture documentation if the transport is no longer shipped.

- `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`
  Update status as the first removal slice lands.

## Implementation Rules For This Slice

- prefer deletion over flagging serial code off in place,
- do not preserve serial compatibility shims,
- do not keep serial-only tests as memorials to removed behavior,
- update docs in the same slice so removal is visible and unambiguous.

## Done Condition

This checklist is satisfied when the serial-removal slice can be implemented as one coherent change set touching:

- module sources,
- build inclusion,
- tests,
- current-architecture docs.