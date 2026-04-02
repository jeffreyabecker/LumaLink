# Control Plane Removal Exit Gate

Purpose: define the hard completion criteria for removing the current msgbus control runtime so the repo does not finish in a half-removed state with compatibility layers, shim paths, or obsolete tests still hanging around.

This note satisfies `RESET-04` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Removal-Complete Standard

The control-plane removal backlog is not complete when the old runtime is merely unused in the happy path.

It is only complete when the repo no longer presents the old runtime as a supported production architecture in code, tests, or docs.

## Required Exit Conditions

### 1. No live msgbus runtime in production architecture

- Production paths no longer depend on `src/msgbus/MessageBus.h` as the control-runtime backbone.
- Production ingress code no longer depends on `dispatchToJsonDocument(...)` or equivalent msgbus envelope dispatch as the active transport seam.
- Production modules no longer rely on msgbus transport-binding registration as the source of transport route behavior.

### 2. No built-in control-catalog surface

- `/api/control/catalog` or any equivalent built-in control-catalog publication path is removed.
- Browser or tooling code no longer treats control-catalog metadata as a semantic API manifest.
- Control-catalog DTOs, registration exposure, and binding-manifest semantics are not left behind as dormant compatibility infrastructure.

### 3. No serial-control compatibility residue

- `modules/serial_control/` is deleted or fully retired from active builds.
- No production transport path still depends on the old serial framing or msgbus-envelope contract.
- Serial control is either absent or intentionally replaced elsewhere; it is not left half-disabled behind flags without clear ownership.

### 4. No compatibility layers or shims

- No adapter, wrapper, translation layer, fallback route, or compatibility helper exists solely to preserve the removed runtime shape.
- No code path silently translates old control-catalog assumptions into the new architecture.
- No message-envelope bridge remains in production code just to keep old callers limping along.
- The repo should prefer deletion over compatibility glue.

### 5. No dangling tests that protect the removed runtime

- Unit, integration, or browser tests that only validate the removed msgbus runtime, control-catalog publication, or serial adapter behavior are deleted.
- Tests are not kept merely as memorials to removed contracts.
- Surviving tests must validate either preserved business behavior or the new surviving architecture, not the removed transport/runtime scaffolding.

### 6. No misleading documentation

- Docs no longer describe msgbus as the production control runtime.
- Docs no longer describe the control catalog as the active discovery surface.
- Docs no longer imply that serial control remains a peer transport unless a separate backlog has intentionally reintroduced it.

## Explicit Non-Acceptable End States

The backlog is not done if any of the following remain true:

- the old runtime still compiles and ships "just in case",
- the HTTP layer still includes fallback msgbus route generation for unmigrated endpoints,
- browser code still depends on dynamic control-catalog discovery,
- serial control still exists behind a quiet flag with no real owner,
- failing or skipped tests are left in place to document removed behavior instead of being deleted,
- shim helpers remain because removing them would break obsolete callers that this backlog intended to retire.

## Verification Checklist

Use this checklist before calling the removal effort complete:

- msgbus runtime no longer appears in active production module wiring
- control-catalog endpoint and manifest logic are removed
- serial-control module is removed or fully retired from active builds
- no compatibility wrappers or translation helpers remain for old runtime semantics
- obsolete runtime-specific tests are deleted
- preserved business rules remain documented in `docs/backlog/plan/control-plane-validation-requirements-capture.md`
- docs describe the old control runtime as removed, not transitional

## Relationship To Follow-On Work

This exit gate is intentionally stricter than “replacement exists somewhere.”

The follow-on replacement backlog may choose any valid new control architecture, but it must not rely on this backlog leaving compatibility glue behind. This backlog finishes by removing the old system cleanly, not by creating a blended intermediate architecture.