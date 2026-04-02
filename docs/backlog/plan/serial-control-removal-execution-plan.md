# Serial Control Removal Execution Plan

Purpose: define the actual deletion steps for removing serial-control code and residue from the repo.

This artifact supports `RESET-15` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Scope

Remove serial-control residue from:

- source files,
- module metadata,
- build include paths,
- tests,
- docs that still describe serial as active current architecture.

## Removal Steps

1. Delete `modules/serial_control/**`.
2. Remove serial references from `modules.json`.
3. Remove serial include paths from `platformio.ini` and `pio/common.ini`.
4. Delete serial-only tests such as `test/test_native/test_a6_serial_stream_framer.cpp`.
5. Update docs that still describe serial as an active peer transport or runtime owner.

## Primary Code Targets

- `modules/serial_control/**`
- `modules.json`
- `platformio.ini`
- `pio/common.ini`
- `test/test_native/test_a6_serial_stream_framer.cpp`

## Documentation Targets

- `docs/vision-plan/08-control-interfaces.md`
- `docs/vision-plan/09-build-system.md`
- `docs/vision-plan/01-project-structure.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/msgbus-transport-bindings.md`

## Guard Rails

- Do not keep serial code behind dormant flags as a quiet compatibility fallback.
- Do not keep serial-only tests as memorials to removed behavior.
- If future serial support is desired later, it should come from a new backlog rather than preserved old code.

## Verification Focus

- no active build target includes serial-control sources,
- no active module metadata or registry references serial control,
- no serial-only tests remain,
- docs no longer imply serial is active current architecture.