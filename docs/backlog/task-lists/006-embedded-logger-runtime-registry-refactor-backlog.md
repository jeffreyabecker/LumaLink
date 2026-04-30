# Embedded Logger Runtime Registry Refactor Backlog

Purpose: define the full implementation work to replace the current JSON-coupled configured logger seam with an embedded-oriented runtime registry model where live logging policy is owned in RAM, JSON is only a boundary codec, and persistence is optional and platform-specific.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `src/logging/LoggerRegistry.h`
- `src/logging/LoggerFactory.h`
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

- `LoggerRegistry` now exists under `src/logging/` and is no longer only passive configuration data.
- The registry owns named emitter, formatter, and logger definitions plus behavior registration seams for emitter, formatter, and filter implementations.
- The current registry seam includes behavior abstractions such as `IEmitLogMessages` and `IFormatLogMessages`, and the filter seam is also moving toward an explicit registry-owned implementation contract.
- The old top-level `lumalink::LoggerFactory` routing implementation has been renamed to `LoggerFactoryBase`.
- A new `lumalink::logging::LoggerFactory` now exists with a stubbed `configure(LoggerRegistry& registry)` seam intended to materialize live routing state from the registry.
- The legacy configured logger path still owns payload parsing and type-specific configuration parsing.
- The concrete logging implementation is published from bootstrap as `ILoggerFactory`, and downstream runtime consumers already depend only on that interface.
- Native host startup still owns early logging bootstrap.
- The repo ownership rules already state that storage medium does not define ownership and that persistence codecs should stay local to the owning boundary rather than being folded into a runtime owner.

## Key Design Correction

The earlier plan missed an important ownership boundary: downstream implementations must remain responsible for parsing the definition payloads for the emitter, formatter, and filter types they introduce.

That matters because:

- the owner of a concrete emitter or formatter type is also the owner of the config contract for that type
- shared logger infrastructure should not need to know every supported type token across native, firmware, or future modules
- centralizing parsing in the shared logger seam would collapse the extension boundary and push host-only or module-specific config knowledge into the core runtime layer

The correct split is:

- shared logging seams own registry structure, runtime routing, and generic bootstrap flow
- downstream logging implementations own type availability, type-specific parsing, and registration of behavior implementations into the registry

## Problem Statement

The current logger seam is still partly shaped around a host-oriented JSON bootstrap path instead of an embedded-oriented runtime ownership model, and the first backlog draft also understated the role of downstream-owned type parsing.

That creates several problems:

- the runtime logger owner is coupled to ArduinoJson and JSON document shape
- the logging configuration API is defined in terms of transport payloads instead of a transport-free model
- the design implies filesystem-backed JSON as a privileged configuration source, even though embedded targets may prefer compile-time defaults, compact binary persistence, NVS-like storage, or no persisted override at all
- adding another config source would require teaching the logger owner about another transport instead of reusing a shared runtime model
- moving all parsing into the shared logging seam would make core logging code responsible for downstream-specific emitter and formatter type contracts that should remain owned by the implementations that provide those types

## Implementation Goal

Land a runtime-registry logging design with these properties:

- `LoggerFactoryBase` remains the low-level source-handle creation and event-routing seam
- `logging::LoggerFactory` becomes the registry-driven runtime configuration seam that materializes live routing from `LoggerRegistry`
- `LoggerRegistry` becomes the authoritative in-memory description of available logging types and configured named routes
- the registry remains transport-free, but it is not only passive DTO state; it also owns interfaces for emitter, formatter, and filter behavior registration
- JSON decode and encode move to dedicated boundary codecs or loaders that populate `LoggerRegistry`
- persistence becomes an optional provider seam outside the core logger owner
- native runtime startup may still load JSON, but JSON remains only one adapter around the same registry model
- downstream implementations continue owning parsing for the type tokens they introduce and register the resulting behavior implementations into the registry
- embedded targets can boot from compile-time defaults and optionally apply a compact persisted registry without changing the logger core

## Scope Guardrails

- Keep downstream logger consumers on `ILoggerFactory`; do not widen logger dependencies through the app or module graph.
- Do not introduce typed `ConfigurationManager` helpers or trait-based persistence abstractions for logging.
- Keep JSON-specific code out of the core logger factory public header.
- Keep the runtime registry transport-free and storage-free.
- Keep type-specific parsing owned by the downstream implementation that defines the supported type token.
- Prefer small interfaces and owner-local parsing helpers over parser template layers in public headers.
- Do not require a filesystem-backed config source for logger bootstrap.
- Avoid broad module or app refactors beyond the logger seam, bootstrap integration, and focused docs or tests needed by this change.
- Preserve safe default logging when no external configuration is available.

## Target Architecture

### Runtime ownership

- `LoggerFactoryBase` owns low-level sink callbacks, per-source logger creation, and event dispatch.
- `logging::LoggerFactory` owns registry-driven materialization of live routing state from `LoggerRegistry`.
- `LoggerRegistry` owns the desired logging policy model in RAM during bootstrap and reconfiguration, including registered behavior implementations for known emitter, formatter, and filter types.
- Bootstrap owners such as `NativeRuntimeHost` decide which registry source to apply and when.

### Boundary adapters

- Boundary codecs or loaders decode and optionally encode configuration documents to or from `LoggerRegistry`.
- Shared boundary code may decode generic registry structure, but downstream implementations remain responsible for parsing and validating type-specific emitter, formatter, and filter payloads for the types they own.
- `ILoggerRegistryProvider` or equivalent provider seam loads an optional `LoggerRegistry` from platform-specific storage.
- Native runtime may implement a filesystem JSON provider.
- Embedded firmware may use compile-time defaults only, or later add a compact-storage provider without changing the logger core.

### Data flow

1. Bootstrap creates a default `LoggerRegistry`.
2. Bootstrap or a downstream logging implementation registers available emitter, formatter, and filter behavior types into that registry.
3. Bootstrap optionally asks a provider for an override registry payload and delegates type-specific parsing to the downstream implementation that owns those types.
4. Bootstrap applies the resulting registry into `logging::LoggerFactory`.
5. Downstream code continues using `ILoggerFactory::createLogger(...)` only.

## Task List

### 1. Define the transport-free runtime registry model

- Status: `done`
- Add a dedicated logging model seam, recommended under `src/logging/`.
- Keep emitter, formatter, and logger definitions separate from transport payload formats.
- Keep the registry transport-free, but allow it to own abstract behavior registration seams for emitters, formatters, and filters.
- Use the registry to hold both named configured definitions and the available implementation types that can realize those definitions.
- Define explicit fields for:
  - emitter name and type token
  - formatter name and type token
  - logger name, level, emitter reference, and formatter reference
- Deferred: Define and settle the filter abstraction shape so it matches the emitter and formatter seams as a first-class registry concept. 
- Keep the registry model free of ArduinoJson, filesystem, and provider dependencies.
- Do not move type-specific parse logic into this task; that remains downstream-owned even after the registry shape is finalized.

### 2. Make the logger factory model-first instead of payload-first

- Status: `todo`
- Complete `logging::LoggerFactory::configure(LoggerRegistry& registry)` as the model-oriented materialization seam.
- Keep `LoggerFactoryBase` focused on logger creation, sink routing, and low-level event dispatch.
- Move registry-driven materialization into the new `logging::LoggerFactory` rather than continuing to grow payload-first behavior in `ConfigedLoggerFactory`.
- Keep the current `ILoggerFactory` consumer contract stable so app and module code do not need to understand the registry.
- Ensure the registry-driven logger factory public header stays free of ArduinoJson includes.

### 3. Move default policy into the registry seam

- Status: `done`
- Keep default behavior registration and default named definitions in the registry seam rather than in payload-first configured logger classes.
- Define defaults in terms of runtime policy, not missing JSON behavior.
- Ensure there is always a deterministic fallback registry available during bootstrap.
- Confirm the default model works for both native host and embedded firmware without depending on filesystem access.

### 4. Isolate JSON parsing into a boundary codec

- Status: `todo`
- Add dedicated JSON boundary seams for registry loading.
- Move shared JSON-structure handling out of `LoggerFactoryBase` and any future registry-driven factory code.
- Keep type-specific parsing delegated to the downstream implementation that owns the relevant emitter, formatter, or filter type token.
- Keep validation explicit and boundary-local.
- Return structured success or failure results that bootstrap code can diagnose without coupling runtime routing logic to JSON internals.
- If JSON encode is needed, keep it alongside the decode path in the same boundary seam.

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
- Keep native-specific emitter and formatter payload parsing inside the native logging implementation because native logging owns those type tokens.
- Ensure missing or invalid config degrades to the default registry rather than preventing startup.
- Reconcile this work with `005-native-runtime-logger-config-initialization-backlog.md` so native JSON initialization becomes one phase of the broader registry design rather than a competing seam.

### 7. Rework factory materialization around registry application

- Status: `todo`
- Update runtime materialization paths to consume registry definitions and registered behavior implementations rather than parser-owned config objects.
- Preserve current materialization concepts:
  - emitter lookup and invocation
  - formatter lookup and invocation
  - filter lookup and invocation
  - source-prefix routing or equivalent logger matching behavior
- Keep runtime materialization isolated from persistence and transport concerns.
- Ensure diagnostics for missing or unsupported emitter, formatter, or filter references still remain available through bootstrap-safe paths.

### 8. Decide the extension seam for platform-specific emitter and formatter types

- Status: `todo`
- Define how native-only emitters, formatters, and filters participate in the registry-driven model.
- Recommended first pass:
  - keep core runtime tokens minimal
  - let downstream implementations own registration and parsing of the types they provide
  - avoid pushing host-only sink details into shared embedded-facing headers unless they are already part of the intended cross-platform contract
- Document whether token support is fixed at compile time, extended by subclassing, or injected through registry-owned helper registration.

### 9. Update bootstrap integration in native runtime

- Status: `todo`
- Refactor `NativeRuntimeHost` startup so it:
  - creates or acquires the default registry
  - registers native-owned emitter, formatter, and filter implementations into that registry
  - optionally loads a native override registry through the provider seam
  - applies the resulting registry into the bootstrap-owned `logging::LoggerFactory`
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
- Add tests that confirm downstream-owned parsing is only responsible for the type tokens registered by that downstream implementation.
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
- Decide the end-state relationship between `LoggerFactoryBase`, the new registry-driven `logging::LoggerFactory`, and any remaining `ConfigedLoggerFactory` compatibility seam.
- If `ConfigedLoggerFactory` remains temporarily, keep it explicitly transitional and avoid letting it become the long-term registry owner.
- Remove now-unused JSON helper templates and includes from shared logger seams once downstream-owned parsing replacements are in place.
- Keep backward-compatibility shims only if a concrete integration point still requires them during the transition.

## Suggested Delivery Order

1. Define the transport-free registry model and default registry creation.
2. Complete the registry-driven `logging::LoggerFactory::configure(...)` path over that registry.
3. Move JSON decode logic into boundary codecs or loaders while preserving downstream-owned type parsing.
4. Add the optional provider seam.
5. Integrate native runtime JSON loading through that provider seam and native-owned type parsers.
6. Add focused tests for registry application, codec behavior, and native bootstrap fallback.
7. Update ownership and usage docs to match the landed design.

## Exit Criteria

This backlog is complete when:

- the registry-driven logger factory no longer depends on ArduinoJson in its public API
- live logging policy is expressed through `LoggerRegistry`, including registered emitter, formatter, and filter behavior types plus named configured routes
- bootstrap applies a default or provider-loaded registry into the runtime logger factory
- JSON decode is isolated to dedicated codec or provider boundaries
- downstream implementations remain the owners of type-specific parsing for the emitter, formatter, and filter types they provide
- native runtime JSON config remains supported only as one adapter around the shared registry model
- embedded startup no longer implies filesystem-backed JSON as a required logging configuration path
- downstream app, render, and module consumers continue depending only on `ILoggerFactory`
- focused tests cover the registry application path, JSON codec path, and native fallback bootstrap behavior
- documentation matches the new ownership and boundary model