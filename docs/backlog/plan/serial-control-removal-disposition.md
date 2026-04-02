# Serial Control Removal Disposition

Purpose: record the explicit disposition of serial control for the removal backlog so the repo does not carry the old module forward by inertia.

This note satisfies `RESET-07` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Decision

Serial control is removed in this backlog.

It is not a migration target and it is not preserved behind a compatibility layer, feature flag, or placeholder adapter.

## Basis For Decision

- `modules/serial_control/firmware/SerialControlModule.cpp` is a direct consumer of the old msgbus runtime.
- `modules/serial_control/firmware/SerialControlModule.cpp` depends on `dispatchToJsonDocument(...)` and the old message-envelope model.
- `modules.json` already marks `serial_control` as disabled.
- `src/module/ModuleRegistry.h` no longer registers the serial module in active module wiring.
- Keeping serial around would preserve a second ingress path tied to the runtime this backlog is trying to delete.

## Additional Removal Work Still Required

Even though the module is already disabled in some places, the repo still carries serial-related residue that should be removed during teardown:

- `modules/serial_control/**`
- `platformio.ini` include path for `modules/serial_control/firmware`
- serial-specific tests, docs, or helper code that only exist for the old runtime path

## Explicit Non-Goals

- no replacement serial protocol is designed here,
- no placeholder serial shim is kept for future use,
- no attempt is made to preserve the old message envelope, framing, or adapter behavior.

## Temporary Policy During Teardown

- If serial-related code causes build or test failures while the old runtime is being removed, delete the old serial code rather than repairing it.
- Do not retain disabled serial code as dormant infrastructure once removal work reaches that part of the tree.

## Handoff To Future Replacement Work

If a future backlog wants serial control back, it should start from a clean-slate design decision and should not inherit:

- the old msgbus envelope format,
- the old framing model,
- the old `SerialControlModule` implementation,
- the assumption that serial must remain a peer transport at all times.

## Done Condition

This disposition is satisfied when serial control is absent from active builds, active module wiring, and protected tests, with no compatibility residue left behind.