# PicoLED OpenAPI Accessor Service Backlog

Purpose: replace the current generated-header OpenAPI publication path with a builder-interface or accessor service that the `http` module can publish through `ServiceRegistry` and use to serve `/api/openapi.json` without binding controllers directly to one generated header constant.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/backlog/task-lists/002-http-service-layer-replacement-backlog.md`
- `docs/backlog/plan/http-service-layer-openapi-draft.yaml`
- `docs/vision-plan/07-web-and-http.md`
- `docs/usage/app-state-ownership.md`
- `src/module/ServiceRegistry.h`
- `modules/http/firmware/HttpModule.cpp`
- `modules/http/firmware/HttpOpenApiController.cpp`
- `tools/gen_http_openapi.py`

## Current State

- `tools/gen_http_openapi.py` emits `web/generated/http-openapi.json` for browser tooling and `modules/http/firmware/generated/HttpOpenApiDocument.h` for firmware.
- `HttpOpenApiController` currently includes the generated header directly and serves `HttpOpenApiDocumentJson` as a static `std::string_view` response body.
- `HttpModule` currently publishes `HttpServer` and `HttpServerConfig` through `ServiceRegistry`, but it does not publish an OpenAPI document accessor or builder service.
- The emitted OpenAPI document exists as a useful firmware-side artifact, but it is not yet exposed as a reusable module service for other in-process consumers.

NOTE: Generator removal and accessor work are now implemented. The repository no longer contains `tools/gen_http_openapi.py` nor the firmware generated header; controllers register OpenAPI fragments at module setup and `HttpModule` publishes an `IHttpOpenApiAccessor` implementation. A runtime compose endpoint (`/api/openapi.json`) is served from the published accessor; web build tooling uses `tools/fetch_runtime_openapi.py` to obtain the composed document for browser generation.

## Problem Statement

The current implementation is good enough for serving `/api/openapi.json`, but it is too tightly coupled to one delivery mechanism.

- The route controller reaches directly into a generated header instead of consuming a service owned by the `http` module.
- Other runtime consumers cannot retrieve the emitted OpenAPI document through the same service-registry seam used for `HttpServer` and related HTTP-owned services.
- The generated firmware artifact is treated as a controller-local include instead of a reusable read-only capability published by the module that owns the HTTP contract.
- The repo has no explicit ownership rule for how an immutable generated API document should be surfaced to in-process consumers once firmware is built.

## Implementation Target

This backlog converts the firmware-facing OpenAPI artifact from a direct generated-header include into a module-owned accessor seam.

Target end state:

- The emitted OpenAPI document remains generator-owned and aligned with `docs/backlog/plan/http-service-layer-openapi-draft.yaml` plus the implemented HTTP surface.
- Firmware generation emits a builder-oriented or accessor-oriented seam that the `http` module can depend on without embedding controller-specific assumptions.
- `HttpModule` publishes an OpenAPI document service through `ServiceRegistry` using an explicit service tag and stable lifetime rules.
- `HttpOpenApiController` serves `/api/openapi.json` by delegating to the published accessor service rather than including the generated header directly.
- Other in-process consumers can retrieve the same read-only OpenAPI accessor from the service registry without duplicating document-loading logic.

## Scope

This backlog owns:

- defining the firmware-side builder or accessor contract for the emitted OpenAPI document,
- defining how the `http` module publishes that contract through `ServiceRegistry`,
- updating generator output as needed so the firmware artifact supports the chosen accessor seam,
- refactoring the `/api/openapi.json` controller to consume the service-published accessor,
- adding tests that prove the registry seam and HTTP endpoint both resolve to the same document,
- updating related HTTP backlog or architecture docs to describe the new ownership boundary.

This backlog does not own:

- changing the browser-facing OpenAPI route path or semantics,
- changing the draft API surface itself,
- moving OpenAPI generation to runtime reflection over route registration,
- reviving control-catalog metadata or msgbus transport bindings as HTTP contract sources,
- redesigning frontend generated-client behavior beyond consuming the same emitted spec as before.

## Design Rules

- The emitted OpenAPI document remains the source of truth; the new service seam must not rebuild the spec dynamically from registered routes.
- The OpenAPI accessor is read-only and should reflect immutable generated data with clear lifetime semantics.
- `HttpModule` owns service publication because it owns the HTTP contract surface.
- Controllers and downstream consumers should depend on a narrow accessor interface or equivalent builder-owned service, not on generated header globals.
- The service-registry addition should be explicit and discoverable, following the existing `HttpServer` and `HttpServerConfig` publication pattern.
- The solution should preserve the current ability to serve `/api/openapi.json` without filesystem dependency at request time.
- Do not introduce ad hoc fallback code paths that load a second OpenAPI source when the generated firmware artifact is already present.
- Keep generated and handwritten responsibilities separate: the generator owns document content, while the `http` module owns publication and endpoint wiring.

## Proposed Phases

### Phase A - Contract And Ownership

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OAS-01 | done | Define the firmware-side OpenAPI accessor or builder contract | none | A narrow `IHttpOpenApiAccessor` C++ interface exposes the emitted OpenAPI document as a `std::string_view` and is checked into `modules/http/firmware/HttpOpenApiAccessor.h` |
| OAS-02 | done | Add `ServiceRegistry` support for the OpenAPI document service | OAS-01 | `ServiceRegistry` exposes `HttpOpenApiAccessorServiceTag` and the `HttpModule` publishes the chosen accessor contract during `publishServices()` |
| OAS-03 | done | Document lifetime and ownership rules for the generated OpenAPI document service | OAS-01, OAS-02 | The accessor returns `std::string_view` pointing at generator-owned static storage (the generated header constant). `HttpModule` constructs the accessor implementation and publishes it; consumers must treat the view as valid for read-only use and must not retain references across module teardown. |

### Phase B - Generator And Module Refactor

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OAS-04 | doing | Remove `tools/gen_http_openapi.py` and migrate OpenAPI fragment emission into controllers and modules | OAS-01 | Each HTTP controller exposes a `registerOpenApi(const std::string& route, JsonDocument&&)` (or equivalent) and `registerComponent(const std::string& name, JsonDocument&&)` method; controllers register their paths/components with the `IHttpOpenApiAccessor` during module setup so the composed document is produced at runtime. The generator script is removed and browser tooling adapts to consume the composed emitted document or an equivalent build artifact. |
| OAS-04 | done | Remove `tools/gen_http_openapi.py` and migrate OpenAPI fragment emission into controllers and modules | OAS-01 | Each HTTP controller exposes a `registerOpenApi(const std::string& route, JsonDocument&&)` (or equivalent) and `registerComponent(const std::string& name, JsonDocument&&)` method; controllers register their paths/components with the `IHttpOpenApiAccessor` during module setup so the composed document is produced at runtime. The generator script is removed and browser tooling adapts to consume the composed emitted document or an equivalent build artifact. |
| OAS-05 | done | Publish the OpenAPI accessor service from `HttpModule` | OAS-02, OAS-04 | `HttpModule::publishServices()` publishes the OpenAPI accessor alongside `HttpServer` and `HttpServerConfig` |
| OAS-06 | done | Refactor `HttpOpenApiController` to consume the published accessor service | OAS-04, OAS-05 | The controller no longer includes or references the generated document header directly and serves the route through the module-owned service seam |

### Phase C - Validation And Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OAS-07 | todo | Add tests for service publication and document access parity | OAS-05, OAS-06 | Native tests prove the registry-published accessor resolves successfully and that `/api/openapi.json` serves the same content exposed by the service |
| OAS-07 | done | Add tests for service publication and document access parity | OAS-05, OAS-06 | Native tests prove the registry-published accessor resolves successfully and that `/api/openapi.json` serves the same content exposed by the service |
| OAS-08 | done | Remove stale generated-header assumptions from docs and helper code | OAS-06 | No active design doc or helper describes the OpenAPI document as a controller-private generated constant include |
| OAS-09 | done | Ensure `web_frontend` consumes the runtime-composed OpenAPI document | OAS-04, OAS-06 | `web_frontend` build scripts and dev server consume `web/generated/http-openapi.json` produced by `tools/fetch_runtime_openapi.py`; the frontend's API-generation step (`gen_web_http_api.py`) is invoked successfully in `npm run generate:api` and dev/prod builds. |
| OAS-09 | todo | Cross-link the follow-on work from the main HTTP rebuild backlog | OAS-01 | `002-http-service-layer-replacement-backlog.md` points readers to this backlog for the service-publication refactor |

## Acceptance Criteria

- The `http` module exposes one authoritative in-process OpenAPI document accessor through `ServiceRegistry`.
- `/api/openapi.json` is served through that accessor rather than through a controller-local generated-header constant.
- The generated firmware artifact still comes from the repo-local generator and does not require runtime route introspection.
- The browser generation flow remains aligned with the same emitted spec content.
- Tests cover both registry access and HTTP access to the document.

## Risks

- Over-designing the seam into a generic reflection framework instead of a narrow read-only accessor.
- Blurring generated-content ownership with HTTP route-registration ownership.
- Accidentally introducing duplicate document sources for firmware and browser consumers.
- Publishing a service with unclear lifetime guarantees or controller-only construction rules.