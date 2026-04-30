# Embedded Logger Runtime Registry Refactor Backlog

Purpose: define the full implementation work to replace the current JSON-coupled configured logger seam with an embedded-oriented runtime registry model where live logging policy is owned in RAM, JSON is only a boundary codec, and persistence is optional and platform-specific.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `src/Logger.h`
- `src/LoggerFactory.h`
- `src/LoggerFactory.cpp`
- `modules/native_runtime/firmware/NativeRuntimeHost.cpp`
- `modules/native_runtime/firmware/LoggerSinks.h`
- `src/module/ServiceRegistry.h`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/02-coding-guidelines.md`
- `docs/vision-plan/07-web-and-http.md`

## Current State

- `logging::ConfigedLoggerFactory` currently owns three concerns in one class:
  - live sink routing and logger creation
  - mutable emitter, formatter, and sink configuration state
  - ArduinoJson-based config parsing
- The configured logger API is payload-first through `installFromPayload(const JsonDocument&)` rather than model-first.
- The concrete logging implementation is published from bootstrap as `ILoggerFactory`, and downstream runtime consumers already depend only on that interface.
- Native host startup owns early logging bootstrap, but the current design still encourages the logging owner to understand JSON directly.
- The repo ownership rules already state that storage medium does not define ownership and that persistence codecs should stay local to the owning boundary rather than being folded into a runtime owner.

## Problem Statement

The current logger seam is shaped around a host-oriented JSON bootstrap path instead of an embedded-oriented runtime ownership model.

That creates several problems:

- the runtime logger owner is coupled to ArduinoJson and JSON document shape
- the logging configuration API is defined in terms of transport payloads instead of a transport-free model
- the design implies filesystem-backed JSON as a privileged configuration source, even though embedded targets may prefer compile-time defaults, compact binary persistence, NVS-like storage, or no persisted override at all
- adding another config source would require teaching the logger owner about another transport instead of reusing a shared runtime model

## Implementation Goal

Land a runtime-registry logging design with these properties:

- `LoggerFactory` remains the runtime-owned source-handle creation and event-routing seam
- a transport-free in-memory `LoggerRegistry` model becomes the authoritative mutable logging policy representation
- JSON decode and encode move to a dedicated boundary codec that produces or consumes `LoggerRegistry`
- persistence becomes an optional provider seam outside the core logger owner
- native runtime startup may still load JSON, but JSON remains only one adapter around the same registry model
- embedded targets can boot from compile-time defaults and optionally apply a compact persisted registry without changing the logger core

## Scope Guardrails

- Keep downstream logger consumers on `ILoggerFactory`; do not widen logger dependencies through the app or module graph.
- Do not introduce typed `ConfigurationManager` helpers or trait-based persistence abstractions for logging.
- Keep JSON-specific code out of the core logger factory public header.
- Keep the runtime registry model transport-free and storage-free.
- Prefer plain model structs and explicit free functions over parser template layers in public headers.
- Do not require a filesystem-backed config source for logger bootstrap.
- Avoid broad module or app refactors beyond the logger seam, bootstrap integration, and focused docs or tests needed by this change.
- Preserve safe default logging when no external configuration is available.

## Target Architecture

### Runtime ownership

- `LoggerFactory` owns live sink callbacks, per-source logger creation, and rebuild of active routing state.
- `LoggerRegistry` owns the desired logging policy model in RAM during bootstrap and reconfiguration.
- Bootstrap owners such as `NativeRuntimeHost` decide which registry source to apply and when.

### Boundary adapters

- `JsonLoggerRegistryCodec` decodes and optionally encodes JSON documents to or from `LoggerRegistry`.
- `ILoggerRegistryProvider` or equivalent provider seam loads an optional `LoggerRegistry` from platform-specific storage.
- Native runtime may implement a filesystem JSON provider.
- Embedded firmware may use compile-time defaults only, or later add a compact-storage provider without changing the logger core.

### Data flow

1. Bootstrap creates a default `LoggerRegistry`.
2. Bootstrap optionally asks a provider for an override registry.
3. Bootstrap applies the resulting registry into `LoggerFactory`.
4. Downstream code continues using `ILoggerFactory::createLogger(...)` only.

## Task List

### 1. Define the transport-free runtime registry model

- Status: `todo`
- Add a dedicated logging model seam, recommended under `src/logging/`.
- Move emitter, formatter, and sink definitions out of `LoggerFactory.h` into transport-free model types.
- Replace inheritance-heavy config parsing helpers with plain definition structs unless a specific runtime need justifies polymorphism.
- Define explicit fields for:
  - emitter name and type token
  - formatter name and type token
  - sink name, level, emitter reference, and formatter reference
- Keep the registry model free of ArduinoJson, filesystem, and provider dependencies.

### 2. Make the logger factory model-first instead of payload-first

- Status: `todo`
- Replace `installFromPayload(const JsonDocument&)` with a model-oriented API such as `applyRegistry(const LoggerRegistry&)`.
- Keep logger creation, sink routing, and runtime materialization in the factory.
- Keep the current `ILoggerFactory` consumer contract stable so app and module code do not need to understand the registry.
- Ensure the logger factory public header no longer needs ArduinoJson includes once the split is complete.

### 3. Move default policy into the registry seam

- Status: `todo`
- Replace factory-local default config installation with a registry-owned default creation path such as `LoggerRegistry::createDefault()`.
- Define defaults in terms of runtime policy, not missing JSON behavior.
- Ensure there is always a deterministic fallback registry available during bootstrap.
- Confirm the default model works for both native host and embedded firmware without depending on filesystem access.

### 4. Isolate JSON parsing into a boundary codec

- Status: `todo`
- Add a dedicated JSON codec seam, recommended as `JsonLoggerRegistryCodec`.
- Move the current JSON-specific parse helpers out of `LoggerFactory.h` and `LoggerFactory.cpp` into that codec.
- Keep validation explicit and boundary-local.
- Return structured success or failure results that bootstrap code can diagnose without coupling runtime routing logic to JSON internals.
- If JSON encode is needed, keep it alongside the decode path in the same codec seam.

### 5. Define the provider seam for optional persisted registry loading

- Status: `todo`
- Introduce an optional provider interface or equivalent bootstrap-local seam for loading `LoggerRegistry`.
- Keep this seam outside `LoggerFactory`.
- Decide whether save support is needed in the first pass; if not, scope the first interface to load-only.
- Avoid making persistence format or storage medium part of the registry model itself.
- Keep the provider contract small enough that native JSON, MessagePack, NVS-style storage, or compile-time-only providers can all satisfy it.

### 6. Implement a native-host JSON provider as one adapter, not the core seam

- Status: `todo`
- Add a native-only provider that reads logger config from the existing native runtime path policy.
- Use filesystem plus ArduinoJson only inside the native boundary adapter and codec.
- Ensure missing or invalid config degrades to the default registry rather than preventing startup.
- Reconcile this work with `005-native-runtime-logger-config-initialization-backlog.md` so native JSON initialization becomes one phase of the broader registry design rather than a competing seam.

### 7. Rework factory materialization around registry application

- Status: `todo`
- Update runtime materialization paths to consume registry definitions rather than parser-owned config objects.
- Preserve current materialization concepts:
  - emitter creation
  - formatter creation
  - sink-level filtering
  - source-prefix routing or equivalent sink matching behavior
- Keep runtime materialization isolated from persistence and transport concerns.
- Ensure diagnostics for unsupported emitter or formatter references still remain available through bootstrap-safe paths.

### 8. Decide the extension seam for platform-specific emitter and formatter types

- Status: `todo`
- Define how native-only emitters such as console or file sinks participate in the registry-driven model.
- Recommended first pass:
  - keep core runtime tokens minimal
  - let native bootstrap own registration or materialization of native sink types
  - avoid pushing host-only sink details into shared embedded-facing headers unless they are already part of the intended cross-platform contract
- Document whether token support is fixed at compile time, extended by subclassing, or injected through bootstrap-owned helper registration.

### 9. Update bootstrap integration in native runtime

- Status: `todo`
- Refactor `NativeRuntimeHost` startup so it:
  - creates or acquires the default registry
  - optionally loads a native override registry through the provider seam
  - applies the resulting registry into the bootstrap-owned logger factory
- Keep bootstrap diagnostics understandable before the configured registry is active.
- Preserve existing publication of the concrete logger implementation through `service_tags::LoggerFactory`.

### 10. Define the embedded-firmware bootstrap story explicitly

- Status: `todo`
- Document and implement the first embedded behavior, recommended as:
  - boot from compile-time default registry
  - no filesystem dependency required for logger startup
  - optional future persisted override seam left open but not required for this task
- Confirm the firmware path does not assume JSON documents, host file paths, or native sink types.
- If no firmware-side provider is implemented in this phase, make that an explicit design choice rather than an accidental omission.

### 11. Add focused tests for model, codec, and bootstrap behavior

- Status: `todo`
- Add tests for the transport-free registry model and factory application behavior.
- Add codec-focused tests for valid and invalid JSON decode paths.
- Add native bootstrap tests for:
  - missing config uses default registry
  - malformed JSON uses default registry with diagnostics
  - valid JSON applies expected routing behavior
- Add tests that confirm downstream logger consumers continue working through `ILoggerFactory` without registry knowledge.
- Prefer narrow tests over broad full-startup coverage unless a specific bootstrap path requires integration coverage.

### 12. Update docs to match the new ownership model

- Status: `todo`
- Update `docs/usage/app-state-ownership.md` to describe the logger registry as the runtime-owned logging policy model if the final implementation changes the current state inventory wording.
- Add or update the nearest logging usage note to document:
  - the registry ownership model
  - JSON as a boundary adapter only
  - native JSON loading as an optional provider path
  - embedded default-registry bootstrap behavior
- Remove or revise any documentation that still implies logger configuration is fundamentally a JSON-file concern.

### 13. Clean up naming and migration details

- Status: `todo`
- Decide whether to keep the existing `ConfigedLoggerFactory` spelling temporarily for low churn or rename it as part of the refactor.
- If renamed, do it deliberately and keep the change cohesive with the registry split rather than as a separate drive-by rename.
- Remove now-unused JSON helper templates and includes from the logger factory seam.
- Keep backward-compatibility shims only if a concrete integration point still requires them during the transition.

## Suggested Delivery Order

1. Define the transport-free registry model and default registry creation.
2. Convert the logger factory to apply a registry rather than a JSON payload.
3. Move JSON decode logic into a boundary codec.
4. Add the optional provider seam.
5. Integrate native runtime JSON loading through that provider seam.
6. Add focused tests for registry application, codec behavior, and native bootstrap fallback.
7. Update ownership and usage docs to match the landed design.

## Exit Criteria

This backlog is complete when:

- the core logger factory no longer depends on ArduinoJson in its public API
- live logging policy is expressed through a transport-free `LoggerRegistry` model
- bootstrap applies a default or provider-loaded registry into the runtime logger factory
- JSON decode is isolated to a dedicated codec or provider boundary
- native runtime JSON config remains supported only as one adapter around the shared registry model
- embedded startup no longer implies filesystem-backed JSON as a required logging configuration path
- downstream app, render, and module consumers continue depending only on `ILoggerFactory`
- focused tests cover the registry application path, JSON codec path, and native fallback bootstrap behavior
- documentation matches the new ownership and boundary model