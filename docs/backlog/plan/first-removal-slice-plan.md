# First Removal Slice Plan

Purpose: choose the first concrete removal slice for the control-plane teardown and define why it is the safest place to start.

This note satisfies `RESET-11` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Selected First Slice

The first removal slice is serial-control residue removal.

That slice includes:

- `modules/serial_control/**`
- build inclusion of `modules/serial_control/firmware`
- serial-specific tests that only protect the removed runtime path
- stale documentation that still presents serial control as an active peer transport in the current architecture

## Why This Slice Comes First

### 1. Lowest live dependency risk

- `modules.json` already marks `serial_control` as disabled.
- `src/module/ModuleRegistry.h` no longer wires the serial module into the active compiled registry.
- the runtime consumer map already classifies serial as removable with no in-scope replacement requirement.

### 2. Clear architectural value

- serial is a direct msgbus ingress consumer,
- removing it immediately reduces the number of live paths tied to `dispatchToJsonDocument(...)`,
- once serial is gone, HTTP becomes the only remaining live ingress dependency on the old runtime.

### 3. Smallest ambiguity

- HTTP still has active rewrite pressure and surviving route decisions to make,
- serial does not,
- this makes serial the cleanest slice to prove the teardown approach before touching the more complex HTTP/browser cutover.

## Slice Boundaries

In scope for the first slice:

- delete `modules/serial_control/` implementation files,
- remove serial include paths from `platformio.ini` and `pio/common.ini`,
- delete serial-only tests such as `test/test_native/test_a6_serial_stream_framer.cpp`,
- update docs that still describe serial as an active peer transport for the current architecture.

Out of scope for the first slice:

- HTTP route rewrite,
- browser cutover away from `web/src/api/catalog.js`,
- removal of the remaining centralized msgbus registrations,
- deletion of broader `src/msgbus/**` runtime infrastructure.

## Risks

- documentation drift if serial is removed in code but still described as active,
- build drift if serial include paths remain after source deletion,
- false confidence if serial removal is treated as sufficient proof that HTTP cutover is easy.

## Success Criteria

- no active build target includes serial-control firmware paths,
- no active module wiring references serial control,
- serial-only tests are gone,
- docs describe serial as removed or explicitly deferred, not active.

## Handoff To Later Slices

After this slice:

- HTTP becomes the next and only remaining live ingress cutover target,
- centralized msgbus registration teardown becomes easier to reason about,
- the repo has proven that removal prefers deletion over dormant compatibility residue.