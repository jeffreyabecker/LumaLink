# Msgbus Runtime Teardown Execution Plan

Purpose: define the concrete execution sequence for removing the old msgbus runtime and registration stack once the cutover prerequisites are satisfied.

This artifact supports `RESET-13` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Preconditions

- serial residue removal slice is complete,
- HTTP no longer requires msgbus-generated route projection or `dispatchToJsonDocument(...)` for surviving production behavior,
- browser code no longer requires `/api/control/catalog`,
- deletable old-runtime tests have already been identified.

## Runtime Teardown Order

1. Remove the last HTTP dependency on msgbus transport bindings and JSON-envelope dispatch.
2. Remove built-in control-catalog publication from the HTTP module.
3. Remove `BootModule` registration of msgbus domain handlers.
4. Delete domain registration helpers under `src/msgbus/**` once no live ingress depends on them.
5. Delete the shared msgbus runtime files once no production wiring references them.

## Primary Code Targets

- `modules/http/firmware/HttpModule.cpp`
- `src/module/BootModule.cpp`
- `src/msgbus/system/**`
- `src/msgbus/rendering/**`
- `src/msgbus/presets/**`
- `src/msgbus/palettes/**`
- `src/msgbus/effects/**`
- `src/msgbus/control/**`
- `src/msgbus/MessageBus.h`
- `src/msgbus/MessageBusTypes.h`

## Guard Rails

- Do not leave fallback msgbus route generation in place for unmigrated HTTP behavior.
- Do not leave `BootModule` half-registering dead runtime handlers.
- Do not keep `src/msgbus/**` files around merely because they still compile.
- Prefer deletion over deactivation once production wiring is cut.

## Verification Focus

- active module wiring no longer references msgbus runtime registration,
- production ingress no longer calls `dispatchToJsonDocument(...)`,
- surviving business rules are still documented in the validation requirements capture note,
- old-runtime tests are removed or rewritten before final cleanup.