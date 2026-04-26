# Logging Sources, Sinks, and Factory Backlog

Purpose: define and sequence the refactor needed to turn the current single-sink logger into a source-aware logging system with sink fanout, formatter separation, and a factory that resolves source-bound loggers for modules and core services.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/vision-plan/09-build-system.md`
- `docs/backlog/plan/architecture/A8-observability-diagnostics-and-operational-safety.md`
- `src/Logger.h`
- `src/Logger.cpp`
- `modules/native_runtime/firmware/NativeRuntimeHost.cpp`
- `modules/arduino_runtime/main_arduino.cpp`

## Problem Statement

The current logging system is centered on one mutable `Logger` instance that owns one sink callback and is passed broadly through the runtime graph.

That shape creates several problems:

- native-host logging is noisy because one console sink receives every accepted event,
- log events do not carry a first-class stable source identifier suitable for filtering,
- modules are not resolved through a logger factory, so source-specific policy cannot be applied at construction time,
- `src/Logger.h` mixes core logging types with JSON codec concerns that belong to sink-specific formatting or transport boundaries,
- the per-level convenience methods duplicate the same logic six times and currently derive `scope` from formatting arguments rather than from explicit caller intent.

We need a design that allows:

- source-bound logger handles for modules and core services,
- multiple sinks with central routing and filtering policy,
- native console spam reduction without weakening retained diagnostics,
- sink-local text or JSON formatting instead of forcing JSON support into the logger core header,
- deferred message factories that can return either a plain message string or a message plus explicit context segments,
- a single templated implementation for level-specific convenience methods.

## Design Sketch

### Core model

- Introduce a small core log record type with stable fields such as:
  - `level`
  - `source`
  - `message`
  - `timestamp`
- Remove the current implicit `scope = {formatted args...}` behavior.
- If contextual segments remain part of the first-pass record, treat them as explicit caller-owned data rather than as a byproduct of formatting arguments.
- Keep any future context or tag fields explicit and opt-in rather than automatically synthesized.

### Logger handle and factory

- Make `Logger` a lightweight source-bound handle rather than the sole owner of process-wide sink policy.
- Introduce a core-owned `LoggerFactory` or `LogRouter` service that:
  - resolves loggers by stable source key,
  - owns sink registration,
  - applies global and per-source filtering policy,
  - fans out events to multiple sinks.
- Prefer constructor-time source binding for modules and core services such as `module.http`, `effects.core`, `render.pipeline`, and `runtime.native`.

### Sinks and formatting

- Split routing from presentation.
- Sinks decide where a record goes such as console, serial, in-memory ring buffer, file, or future diagnostics projection.
- Formatters decide how a record becomes text or JSON.
- Move JSON codec support out of `src/Logger.h` unless the logger core itself becomes the transport contract boundary.

### Ownership and policy

- The authoritative mutable owner of logging policy should be one core-owned router or factory published through the runtime graph.
- Adapters such as native console or Arduino serial remain sinks, not alternate owners of log configuration state.
- Source-level filtering should be able to suppress noisy info logs on the native console while still allowing retained sinks or future diagnostics surfaces to observe those events.

### Template simplification

- Replace duplicated `trace`, `debug`, `info`, `warn`, `error`, and `critical` method bodies with one or two internal templated helpers such as:
  - `logFormatted<Level>(...)`
  - `logDeferred<Level>(...)`
- Keep the public per-level methods as thin wrappers for readability.
- Extend the deferred-message contract so a factory can return either:
  - `std::string`
  - `std::pair<std::string, std::vector<std::string>>`
- Normalize those deferred return shapes through one shared helper rather than duplicating special cases in each level wrapper.
- Do not over-generalize the API beyond the level template seam.

## Non-Goals

- Full distributed tracing or span propagation in the first pass.
- Dynamic high-cardinality labels attached to every event.
- A browser-owned logging source of truth.
- Immediate conversion of every existing log call site to structured context fields.
- Introducing runtime-configurable persistence or remote shipping in the first pass unless a concrete sink requires it.

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| LOG-DEC-1 | todo | Should the core service be named `LoggerFactory`, `LogRouter`, or both with one owning the other? | Prefer names that make policy ownership and handle creation explicit |
| LOG-DEC-2 | todo | What is the canonical source-key naming convention for modules and core services? | Prefer stable dotted keys such as `module.http` and `render.pipeline` |
| LOG-DEC-3 | todo | Should the first pass keep an in-memory retained sink for diagnostics snapshots, or only console and serial sinks? | Native spam reduction is easier if console is not the only sink |
| LOG-DEC-4 | todo | Should compile-time min-level gating remain global, or also support per-source compile-time defaults? | Keep the first pass simple unless compile-time filtering needs to vary by target |
| LOG-DEC-5 | todo | Should `scope` be removed outright, renamed to explicit context, or retained temporarily during migration? | Avoid carrying misleading semantics forward |
| LOG-DEC-6 | todo | Which formatter abstraction is sufficient for first pass: free functions, a concept, or a virtual sink-local formatter seam? | Prefer the smallest seam that supports native text and Arduino JSON |
| LOG-DEC-7 | todo | How much runtime configurability should first-pass sink policy expose? | Start with bootstrap defaults unless a live control-plane requirement exists |
| LOG-DEC-8 | todo | If deferred factories can return message-plus-segments, should the stored field remain `scope` or be renamed to a more explicit context field during the same refactor? | Avoid locking in misleading field names while expanding deferred output support |

## Phase A - Architecture and Contract Lock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| LOG-01 | todo | Define the canonical core log record model including stable source identity | none | The logging design specifies the first-pass record fields and explicitly resolves the current `scope` ambiguity |
| LOG-02 | todo | Define the authoritative owner for logging policy, sink registration, and logger resolution | LOG-01 | The runtime graph has one clear logging-policy owner consistent with state-ownership rules |
| LOG-03 | todo | Define stable source-key naming rules for app, modules, and core services | LOG-01 | Source identifiers are documented and suitable for long-term filtering and diagnostics |
| LOG-04 | todo | Define sink and formatter responsibilities and boundaries | LOG-01 | The design separates routing, sink ownership, and record formatting without leaking transport concerns into the core header |
| LOG-05 | todo | Define first-pass native and Arduino sink policy goals including console-noise reduction | LOG-02, LOG-04 | First-pass default policy for native console and Arduino serial is documented and justified |

## Phase B - Core Logger Refactor

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| LOG-10 | todo | Refactor `src/Logger.h` to keep only core logger types and APIs | LOG-01, LOG-04 | Core logger header no longer depends on sink-specific JSON codec concerns |
| LOG-11 | todo | Add stable source field support to the core log record and logger handle | LOG-01, LOG-03, LOG-10 | Callers can emit records with an explicit stable source identity |
| LOG-12 | todo | Replace duplicated per-level helpers with templated level-dispatch internals | LOG-10 | `trace` through `critical` are thin wrappers over shared templated implementation |
| LOG-13 | todo | Remove implicit formatted-argument-to-scope synthesis from convenience methods | LOG-01, LOG-11, LOG-12 | Logger convenience methods stop generating misleading pseudo-scope data |
| LOG-14 | todo | Preserve or improve compile-time min-level behavior under the refactored helper structure | LOG-12, LOG-DEC-4 | Compile-time filtering remains correct and easy to reason about after deduplication |
| LOG-15 | todo | Extend `DeferredLogMessageFactory` support to accept either `std::string` or `std::pair<std::string, std::vector<std::string>>` | LOG-01, LOG-10, LOG-13 | Deferred log helpers normalize both supported return shapes into one explicit record-construction path |

## Phase C - Router, Factory, and Sink Fanout

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| LOG-20 | todo | Add a core-owned router or factory that resolves source-bound loggers | LOG-02, LOG-03, LOG-11 | Runtime can create multiple source-bound logger handles without duplicating sink policy ownership |
| LOG-21 | todo | Add multi-sink fanout support with deterministic dispatch semantics | LOG-20 | One emitted record can reach multiple sinks in a defined order or policy model |
| LOG-22 | todo | Add global and per-source filtering policy to the router | LOG-20, LOG-21 | Logging policy can suppress noisy sources on selected sinks without disabling logging system-wide |
| LOG-23 | todo | Define bootstrap publication of the logging router or factory through `ServiceRegistry` | LOG-20 | Modules and core services have one consistent discovery seam for source-bound loggers |
| LOG-24 | todo | Add a retained in-memory sink if first-pass diagnostics policy needs non-console visibility | LOG-21, LOG-DEC-3 | Runtime can retain useful logs without coupling diagnostics to console spam |

## Phase D - Sink and Formatter Split

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| LOG-30 | todo | Move JSON codec and serialization support out of `src/Logger.h` into a dedicated formatting or codec seam | LOG-10, LOG-04, LOG-DEC-6 | Logger core header no longer includes JSON support that is only needed by specific sinks |
| LOG-31 | todo | Add a native text formatter or text-format sink implementation for host console output | LOG-04, LOG-21, LOG-30 | Native console rendering is handled outside core logger types |
| LOG-32 | todo | Add an Arduino JSON formatter or sink-local codec path for serial boot logging | LOG-04, LOG-30 | Arduino serial output preserves its JSON payload shape without forcing JSON dependencies into core logger types |
| LOG-33 | todo | Decide whether `logLevelToken` belongs in the core model or formatter support | LOG-30 | Token mapping lives in the narrowest layer that still supports its real consumers |
| LOG-34 | todo | Validate that sink-local formatting does not regress native or Arduino bootstrap behavior | LOG-31, LOG-32 | Existing boot-time logging still works after formatter extraction |

## Phase E - Adoption in Native Runtime and Modules

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| LOG-40 | todo | Migrate native runtime bootstrap to install source-aware sinks through the router rather than a single direct sink callback | LOG-20, LOG-21, LOG-22, LOG-31 | Native host no longer hardwires all accepted logs directly to one global console callback |
| LOG-41 | todo | Define and apply a first-pass native console policy that reduces noise while keeping important startup and fault visibility | LOG-40, LOG-05 | Native console output is materially quieter and still preserves high-value runtime information |
| LOG-42 | todo | Migrate Arduino bootstrap to use the refactored sink and formatter seams | LOG-21, LOG-32 | Arduino boot logging uses the same routing model without regressing existing serial output needs |
| LOG-43 | todo | Update module construction so modules receive source-bound loggers from the factory | LOG-20, LOG-23 | Modules no longer all share one undifferentiated logger identity |
| LOG-44 | todo | Update selected core services such as app, render pipeline, and module manager to use explicit service-specific sources | LOG-20, LOG-43 | High-value core domains emit logs under stable, filterable source keys |

## Phase F - Consumer Migration to Deferred-First Logging

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| LOG-45 | todo | Define contributor guidance for when deferred logging should be the default style versus immediate formatting | LOG-12, LOG-15 | The backlog and follow-on guidance clearly state when callers should prefer deferred factories |
| LOG-46 | todo | Migrate high-volume or potentially suppressed log sites in core runtime to deferred logging by default | LOG-15, LOG-40, LOG-41 | Core runtime call sites that are likely to be filtered or are hot-path-adjacent no longer eagerly format messages by default |
| LOG-47 | todo | Migrate module-owned log call sites to deferred logging by default where eager formatting is not justified | LOG-15, LOG-43, LOG-44 | Module log sites prefer deferred factories unless immediate formatting is simpler and demonstrably appropriate |
| LOG-48 | todo | Review remaining eager-format log calls and document accepted exceptions | LOG-46, LOG-47 | The remaining eager-format log sites are intentional and justified by readability, frequency, or simplicity |

## Phase G - Test and Validation Coverage

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| LOG-50 | todo | Expand focused logger unit tests for source binding, fanout, and nil-sink behavior | LOG-20, LOG-21 | Logger tests cover the new handle and routing behavior at a focused seam |
| LOG-51 | todo | Add tests for per-source filtering and native console policy selection | LOG-22, LOG-41 | Tests prove that noisy sources can be suppressed while important sources remain visible |
| LOG-52 | todo | Add tests for formatter extraction and sink-specific output shape | LOG-30, LOG-31, LOG-32 | Native text and Arduino JSON formatting are validated without coupling those tests to the core logger header |
| LOG-53 | todo | Add regression tests for compile-time min-level gating under templated helper implementation | LOG-12, LOG-14 | The template cleanup does not weaken compile-time filtering semantics |
| LOG-54 | todo | Add migration tests for module and core-service source assignment | LOG-43, LOG-44 | Major runtime emitters are covered by stable expected source keys |
| LOG-55 | todo | Add focused tests for deferred factories returning message-only and message-plus-segments shapes | LOG-15 | Deferred logging accepts both supported return shapes and preserves explicit context segments correctly |
| LOG-56 | todo | Add focused tests or targeted validation for deferred-first consumer migrations | LOG-46, LOG-47, LOG-48 | Consumer migration does not regress emitted content or accidentally force unnecessary eager formatting |

## Phase H - Documentation and Rollout

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| LOG-60 | todo | Update `app-state-ownership.md` with the authoritative logging policy owner and sink projection boundaries | LOG-02, LOG-20 | Ownership documentation captures the new router or factory responsibilities and adapter boundaries |
| LOG-61 | todo | Update observability and diagnostics guidance with the new source-aware logging model | LOG-01, LOG-04, LOG-41 | Logging docs describe sources, sinks, formatter boundaries, and console-noise policy |
| LOG-62 | todo | Add contributor guidance for choosing source keys, adding new sinks, and preferring deferred-first logging where appropriate | LOG-03, LOG-21, LOG-22, LOG-45 | Contributors have a short, stable rule set for extending the logging system and choosing the default call style |
| LOG-63 | todo | Define exit criteria for the first-pass refactor rollout | LOG-50, LOG-51, LOG-52, LOG-53, LOG-56 | The backlog states concrete criteria for declaring the new logging architecture ready |

## Sequencing Notes

- Keep the first implementation split into two practical passes:
  - core-model and template cleanup first,
  - router, sinks, and factory adoption second.
- Treat deferred-first consumer migration as a follow-on adoption pass after the core helper and deferred return-shape support are stable.
- Native-host spam reduction should happen as soon as source-aware filtering exists, even if every module has not been migrated yet.
- Formatter extraction should happen before broad router adoption so sink implementations do not keep depending on logger-core JSON types.
- Any change that alters ownership, bootstrap publication, or control-surface observability must update the corresponding usage docs in the same change.