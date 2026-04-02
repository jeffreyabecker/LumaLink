# Control Plane Runtime Consumer Map

Purpose: identify the active runtime consumers of the current msgbus control runtime, control-catalog metadata, and serial ingress path so the control-plane removal backlog can tear them down in the right order.

This note satisfies `RESET-03` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Summary

The only active production module-level consumers of the current msgbus runtime are:

- the HTTP module,
- the serial-control module.

The main secondary consumer is browser code that depends on the HTTP module's control-catalog endpoint rather than talking to msgbus directly.

No other production module appears to act as a live transport-facing msgbus runtime consumer today.

## Consumer Inventory

### 1. HTTP module

Primary file:

- `modules/http/firmware/HttpModule.cpp`

Current dependency on the old runtime:

- scans registered msgbus transport bindings to generate HTTP routes,
- dispatches request payloads through `MessageBus::dispatchToJsonDocument(...)`,
- appends HTTP transport bindings for the built-in control catalog,
- still acts as the publication path for `/api/control/catalog`.

Removal impact:

- the HTTP module is the main live dependency that must be rewritten or temporarily reduced while msgbus is removed,
- HTTP is already in active rewrite, so preserving the old msgbus-driven HTTP shape is not required,
- if the old msgbus-dependent HTTP code causes build or integration problems during teardown, it is acceptable to comment out obsolete code paths temporarily rather than preserving broken compatibility behavior.

Temporary teardown policy for this backlog:

- prioritize deleting or stubbing msgbus-dependent HTTP code over preserving the old route generator,
- do not keep broken msgbus integration alive just to satisfy transitional build expectations,
- obsolete tests that exist only to preserve the removed runtime shape may be deleted instead of patched forward.

### 2. Serial-control module

Primary files:

- `modules/serial_control/firmware/SerialControlModule.cpp`
- `modules/serial_control/firmware/SerialControlStreamFramer.h`

Current dependency on the old runtime:

- reads framed serial messages,
- requires JSON-object envelopes,
- dispatches directly through `MessageBus::dispatchToJsonDocument(...)`,
- writes framed replies based on the old message envelope model.

Removal impact:

- this module is a direct transport consumer of the old runtime and can be dropped wholesale for now,
- no replacement serial design is required in this backlog.

Decision captured for current planning:

- serial control is not being preserved during this removal effort,
- the serial-control module should be treated as a removal target, not a migration target.

### 3. Browser-side control-catalog consumer

Primary file:

- `web/src/api/catalog.js`

Current dependency on the old runtime:

- fetches `/api/control/catalog`,
- interprets control-catalog transport bindings as semantic API metadata,
- builds the dynamic browser API proxy from that metadata.

Removal impact:

- the browser is not a direct msgbus runtime consumer, but it is a live consumer of the catalog published by the HTTP module,
- control-catalog removal therefore requires browser cutover or temporary feature loss acceptance during the rewrite.

## Non-Consumers For Removal Planning Purposes

The following are important runtime participants but are not counted here as active transport-facing consumers of the old runtime:

- msgbus registration helpers under `src/msgbus/**`,
- app bootstrap and registration code that populate the runtime,
- domain owners such as `RenderingManager`, `EffectManager`, `PaletteCatalogStore`, and `PresetValueStore`.

These are producers, registrars, or domain services around the current runtime, not the active ingress consumers that determine teardown sequencing.

## Teardown Ordering Implications

1. Serial can be dropped immediately because it is a direct consumer with no in-scope replacement requirement.
2. HTTP is the only remaining live production ingress dependency on msgbus once serial is removed.
3. Browser control-catalog dependence is downstream of HTTP and should be treated as part of HTTP cutover, not as an independent msgbus transport.
4. Once HTTP no longer depends on msgbus transport bindings or `dispatchToJsonDocument(...)`, the old runtime no longer has a live production ingress consumer.

## Verification Implications

- Build failures in msgbus-dependent HTTP code should not block teardown indefinitely; temporary stubbing or commenting-out is acceptable during the rewrite.
- Tests that only assert the old msgbus-driven HTTP or serial behavior are not protected artifacts for this removal backlog.
- If such tests fail because the old runtime is being removed, they may be deleted rather than rewritten to preserve obsolete behavior.

## Follow-On Backlog Inputs

- The replacement backlog must assume HTTP is the only in-scope surviving control ingress from this runtime family.
- Any future browser API layer must not depend on control-catalog metadata.
- Any future serial-control design starts from a clean slate and should not inherit the old msgbus envelope or framing model by default.