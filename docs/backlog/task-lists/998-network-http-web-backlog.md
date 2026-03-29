# PicoLED Network, HTTP, and Web Backlog

Purpose: consolidate the network-facing module bootstrap work, HTTP/DDP adapter work, web runtime work, and domain-specific REST/web follow-on items that were previously spread across the execution, palette, and effects backlogs.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

Recent progress snapshot:
- PicoLED now exposes module-facing `HttpServerAdvanced` transport ownership through `ServiceRegistry`, with platform modules publishing transport factories for native and Arduino builds.
- The first-pass `http` module is registered and running as a platform-backed route-host shell rather than a PicoLED-local socket seam.
- Static assets are now served through the shared `HttpServerAdvanced::IFileSystem` seam from `/www` at `/`, while built-in HTTP endpoints currently live under `/api/`.
- Msgbus registration metadata now exposes transport-neutral binding lists for HTTP, websocket RPC, and future transport adapters.
- Generated REST route materialization from transport bindings is now active in the `http` module and dispatches through the shared msgbus JSON boundary.
- Websocket push delivery, adapter parity completion, and richer module health or status catalog work are still pending.

## Consolidation Rules

- Preserve original task IDs from the source backlogs so existing references and dependencies remain valid.
- Keep serial-first and transport-agnostic runtime/domain work in the source backlog that owns the subsystem.
- Track only network, HTTP, DDP, REST, and browser/web runtime work here.

## Current Scope

This backlog now owns:

- network-facing module bootstrap work such as `wifi`, `mqtt`, `mdns`, `ntp`, `http`, `ddp.control`, `e131`, and `artnet`,
- platform transport prerequisite work needed before PicoLED can rely on platform-specific `HttpServerAdvanced` listener and peer adapters,
- transport-exposure metadata that lets network adapters project shared msgbus operations consistently across HTTP, websocket RPC, and future DDP control surfaces,
- HTTP/DDP transport completion and parity work,
- websocket push surfaces for browser-facing live state delivery,
- web runtime bootstrap and `ui.extensions.*` hosting,
- palette and effect REST/web follow-on work that depends on the shared HTTP/web track.

This backlog intentionally does not absorb:

- serial-first control work,
- runtime-only palette/effect contracts that are needed before HTTP/web parity,
- non-network module work such as `dmx`, `ir`, or `output.builder.*`,
- transport-agnostic observability or delivery-hardening tasks.

## Phase A - Transport Test Foundations

Source backlog: [00-execution-backlog-seed.md](00-execution-backlog-seed.md)

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P0-05 | todo | Add native shims for adapter transport boundaries (serial/ddp/http ingress stubs) | A9, A5 | P0-02 | Parity tests can invoke transport-neutral handlers on host |

## Phase B - Network and Web Module Bootstrap

Source backlog: [00-execution-backlog-seed.md](00-execution-backlog-seed.md)

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P5-06 | todo | Bootstrap `wifi` module registration and health reporting | A7 | P5-05 | `wifi` registers in the expected rank slot and exposes healthy/status metadata and planned config/status routes |
| P5-15 | todo | Bootstrap `mqtt` module registration and health reporting | A7, A5 | P5-14 | `mqtt` registers in the expected rank slot and exposes healthy/status metadata and planned MQTT contract surfaces |
| P5-16 | todo | Bootstrap `mdns` module registration and health reporting | A7 | P5-15 | `mdns` registers in the expected rank slot and exposes healthy/status metadata and planned route surface |
| P5-17 | todo | Bootstrap `ntp` module registration and health reporting | A7 | P5-16 | `ntp` registers in the expected rank slot and exposes healthy/status metadata and planned route surface |
| P5-18 | done | Bootstrap `http` module registration, route host shell, and health reporting | A7, A5, A6 | P5-17, NET-02 | `http` registers as the HTTP route host module, exposes healthy/status metadata, can consume the baseline module catalog query without owning it, and starts from the platform-specific `HttpServerAdvanced::IServer` path rather than a PicoLED-local socket seam |
| P5-19 | todo | Bootstrap `ui.extensions.*` module family registration and health reporting | A7, A6 | P5-18 | `ui.extensions.*` family modules register through the module system and expose planned extension descriptors in module metadata |
| P5-20 | todo | Bootstrap `ddp.control` module registration and health reporting | A7, A5 | P5-19, NET-03 | `ddp.control` registers in the expected rank slot and exposes healthy/status metadata and planned DDP adapter contracts through the platform-specific `HttpServerAdvanced::IPeer` seam |
| P5-22 | todo | Bootstrap `e131` module registration and health reporting | A7, A5 | P5-21, NET-03 | `e131` registers independently and exposes healthy/status metadata and planned ingress/config surfaces through the shared platform peer seam |
| P5-23 | todo | Bootstrap `artnet` module registration and health reporting | A7, A5 | P5-22, NET-03 | `artnet` registers independently and exposes healthy/status metadata and planned ingress/config surfaces through the shared platform peer seam |

## Phase C - HttpServerAdvanced Platform Transport Prerequisites

Ownership note:

- These tasks track the PicoLED-side prerequisite work needed before the `http`, `ddp.control`, `e131`, `artnet`, and host-native web/runtime work can rely on platform-specific adapters for `HttpServerAdvanced::IClient`, `IServer`, and `IPeer`.
- The concrete adapter implementations land in the external `adv-http` dependency, but this backlog owns the readiness gate for depending on them from PicoLED modules and host-runtime plans.

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NET-01 | done | Define module-facing transport ownership and factory seams for `HttpServerAdvanced::IServer`, `IClient`, and `IPeer` across firmware and host builds | A5, A6, A11 | P5-17 | PicoLED modules can obtain listener, accepted-client, and datagram-peer instances through explicit platform adapter seams without embedding Pico W or host socket details in shared module code, and the ownership model stays aligned with `app-state-ownership.md` |
| NET-02 | done | Add firmware TCP transport adapters in `adv-http` for `IClient` and `IServer` | A5, A6 | NET-01 | The external HTTP library exposes Pico-platform listener and accepted-client adapters with stable address, port, timeout, connection, and shutdown semantics suitable for the `http` module |
| NET-03 | done | Add firmware UDP peer transport adapter in `adv-http` for `IPeer` with multicast support | A5, A6 | NET-01 | The external HTTP library exposes a Pico-platform datagram peer adapter with `accept()`, `sendTo()`, `beginMulticast()`, and address or port reporting semantics suitable for `ddp.control`, `e131`, and `artnet` modules |
| NET-04 | done | Add host-native socket transport adapters in `adv-http` for `IClient`, `IServer`, and `IPeer` and cover them with transport contract tests | A11, A9 | NET-01 | Host builds can run the same module-hosted HTTP and UDP surfaces through native socket-backed adapters, and transport contract coverage exists for accept, read, write, timeout, shutdown, and multicast behavior without Arduino headers |

## Phase D - HTTP, DDP, and Web Runtime Completion

Source backlog: [00-execution-backlog-seed.md](00-execution-backlog-seed.md)

Gate policy:

- Keep HTTP listener work blocked until `P5-18` and `NET-02` are complete.
- Keep UDP-hosted control or ingress work blocked until the owning module bootstrap task and `NET-03` are complete.
- `P5-18` remains the shell/bootstrap gate for transport-complete HTTP and web runtime work.
- Keep generated HTTP route work blocked until the transport-exposure metadata task is complete.
- Keep render-state streaming work (P4-13, P4-14) blocked until the websocket push endpoint (P4-12) is complete.

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P4-01 | done | Implement `http` module REST control dispatch via shared dispatcher | A5, A7 | P5-18, NET-02, P5-03, P3-03, P3-01, P4-10, P4-11 | REST commands and queries map to CQRS services only through the `http` module and shared control dispatcher |
| P4-02 | blocked | Implement `ddp.control` module dispatch via shared dispatcher | A5, A7 | P5-20, NET-03, P5-03, P3-03, P3-01 | DDP control operations map to CQRS services only through the module-hosted adapter and shared control dispatcher |
| P4-03 | blocked | Extend adapter discovery/catalog projection for `http`, websocket push, and `ddp.control` | A5, A7 | P5-03, P4-01, P4-02, P4-10, P4-12 | Discovery includes `serial.control`, `http`, websocket push capabilities, and `ddp.control` consistently |
| P4-04 | blocked | Implement web runtime bootstrap contract for metadata-driven startup through the `http` module | A6, A7 | P5-03, P4-01, P1-07, P4-10 | Web app can bootstrap from runtime metadata served by the module-hosted HTTP surface |
| P4-05 | blocked | Implement `ui.extensions.*` descriptor endpoint and mount rules | A6, A7 | P5-03, P4-04 | Module-provided settings/effect/editor extensions render correctly |
| P4-06 | blocked | Implement conflict/override UX diagnostics projection | A6, A8 | P5-03, P4-04 | UI can display active overrides and reasons |
| P4-07 | blocked | Add adapter parity tests across REST/Serial/DDP | A5, A9 | P5-03, P0-09, P3-09, P4-01, P4-02, P4-11 | Shared operations produce equivalent status/state outcomes across the supported adapters |
| P4-08 | blocked | Add web runtime contract tests for bootstrap payloads | A6, A9 | P5-03, P4-04 | Payload schema changes fail contract tests |
| P4-09 | done | Bind file-backed HTTP routes to the shared HTTP-library-compatible filesystem seam | A6, A11 | P5-18 | The `http` module consumes file adapters compatible with `HttpServerAdvanced::IFileSystem` instead of Arduino `FS` and `File` types for static assets or other file-backed responses |
| P4-10 | done | Extend msgbus registration and catalog metadata with transport-exposure descriptors for HTTP, websocket RPC, push streams, and future DDP control | A5, A6 | P5-03, P3-03, P3-01 | The control-boundary metadata adds transport-neutral binding lists plus adapter-consumable route, parameter, and success-policy descriptors without moving transport concerns into the message DTOs themselves |
| P4-11 | done | Generate the `http` module REST adapter from transport-exposure metadata | A5, A6, A7 | P5-18, NET-02, P4-10 | The `http` module can enumerate exposed msgbus operations, materialize HTTP routes from metadata, bind path/query/body inputs into one request payload, dispatch through the shared JSON message boundary, and return schema-aligned JSON responses without per-route handwritten boilerplate for baseline control messages |
| P4-12 | done | Add a `render-stream` websocket module that depends on `http` and pushes render snapshots | A5, A6 | P5-18, NET-02 | A dedicated `render-stream` module consumes `HttpServerConfig` from the `http` module, hosts a websocket endpoint for browser clients, and pushes render-state snapshot frames without exposing request or reply control RPC on websocket |
| P4-13 | blocked | Build a render-state push projection fed by `RenderPipeline::notifyPostRenderCallbacks()` using copy-on-write shared snapshots | A4, A5, A6 | P4-12 | Post-render callbacks publish a passive render-state projection as per-segment shared snapshots containing `segmentKey`, `pixels`, and `nextEligibleFrameIndex`, with each update performed by cloning the prior `std::shared_ptr`-owned snapshot state, overwriting the affected segment entries, and atomically swapping the shared projection so websocket push can observe rendered frames without performing network I/O on the render thread or mutating render-owned state directly |
| P4-14 | blocked | Add websocket contract, pacing, and reconnect coverage for render-state push delivery | A6, A8, A9 | P4-12, P4-13 | Tests cover push delivery of render-state snapshot frames, latest-state delivery after reconnect, bounded delivery behavior under slow clients, and render-state push payload stability for the snapshot projection |

## Phase E - Palette REST and Web Follow-on

Source backlog ownership: runtime palette foundations are captured in [00-execution-backlog-seed.md](00-execution-backlog-seed.md), while the REST/web follow-on tasks live here. Palette-definition persistence is externalized to the presets service (`PresetValueStore` plus preset contracts); Phase E should consume that boundary rather than introducing a separate palette-definition storage owner.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PAL-25 | blocked | Add REST/web palette catalog endpoints once web adapters are unblocked | PAL-24 | HTTP adapter exposes palette catalog data using the same CQRS contracts as serial, while persisted palette-definition payloads are read/written through preset contracts |
| PAL-26 | blocked | Build a web palette browser and selector tied to runtime catalog data | PAL-25 | UI can list palettes, inspect metadata, and select active palettes without hard-coded catalogs |
| PAL-27 | blocked | Build a web editor for fixed-stop palettes with create/update/delete flows | PAL-26 | UI edits round-trip through firmware contracts and persist as preset-owned palette-definition payloads via the preset service |
| PAL-28 | blocked | Add generator palette editing UI and validation messaging | PAL-26, PAL-18 | UI can edit generator-backed palettes using the documented registry ids and params, and persist those definitions through preset-owned payloads |
| PAL-29 | blocked | Add display-oriented palette assignment flows in the current system UI | PAL-26, PAL-27, PAL-28, PAL-20 | Users can assign palettes to the display/effect path through the same runtime catalog used by firmware, with persisted authored palettes resolved from preset-owned definitions |
| PAL-32 | blocked | Add adapter parity tests for palette catalog commands and queries | PAL-24, PAL-25 | Serial and REST return equivalent outcomes for shared palette operations |

## Phase F - Effects REST and Web Follow-on

Source backlog: [03-effects-implementation-backlog.md](03-effects-implementation-backlog.md)

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-35 | blocked | Add REST/web effect catalog and effect assignment endpoints | FX-33, FX-34 | HTTP adapter exposes the same effect catalog and assignment flows once the shared HTTP/web track is unblocked |
| FX-36 | blocked | Build metadata-driven web controls for effect parameters and module-provided effect grouping | FX-35 | UI renders typed controls from effect metadata rather than hard-coded per-effect widgets |

## Phase G — Composite Effect Definition (Client-Side)

Source: [`docs/backlog/plan/architecture/A4-composite-effect-definition.md`](../plan/architecture/A4-composite-effect-definition.md)

Ownership note:

- A `CompositeEffectSpec` is a purely control-side and client-side concept. The render pipeline is wholly unchanged: it receives only a fully-resolved `effectStages[]` list through the normal segment render mutation command and has no awareness that a composite spec was involved.
- All implementation work in this phase lands in the web client and, for persistence, through the A10 preset value store seam. No new firmware commands, no new msgbus messages, and no backend changes are required.
- This phase depends on FX-35 being unblocked for the segment mutation path, and on the A10 preset value store boundary being available for spec persistence.
- Current implementation note: the client-side Phase G studio is now present in the web app, including validation, expression evaluation, resolution, preset-store persistence, authoring, and apply flow. The current control surface still does not publish `ms_per_tick` directly, so the client exposes a user-editable timing context that defaults to the firmware baseline of `33` ms until a dedicated timing query exists.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CE-01 | done | Define `CompositeEffectSpec` JSDoc type schema and client-side validation | — | `CompositeEffectSpec`, `AbstractParameterDescriptor` (Slider/Toggle/Select/Lookup variants), `StageSpec`, `LookupChoice`, and expression/ref value union types are defined with JSDoc annotations; a validation function enforces the field contracts from A4: unique contiguous `stageIndex` values, every `expr`/`ref` id exists in `abstractParameters`, no Lookup id appears in `expr` strings, every Lookup has exactly one of `choices` or `builtInType`, `ref` objects reference only Lookup ids, and index 0 uses a source-stage effect id |
| CE-02 | done | Implement the composite expression evaluator | CE-01 | Client-side arithmetic evaluator handles integer/float literals, Slider/Toggle/Select abstract parameter id substitution, device constants (`ms_per_tick`), unary negation, binary `+` `-` `*` `/` with the precedence and left-associativity rules from A4, parenthesized grouping, and built-in functions `min`/`max`/`clamp`/`abs`; final result is rounded to the nearest integer; Lookup ids are rejected at evaluation time with an explicit error |
| CE-03 | done | Implement the composite effect spec resolver | CE-01, CE-02 | Resolver accepts a `CompositeEffectSpec`, an abstract parameter value map, and `ms_per_tick`; produces an ordered `effectStages[]` by copying JSON literals as-is, evaluating `{ "expr": "..." }` values through CE-02 (result rounded and clamped to the backend domain), and substituting Lookup `{ "ref": "param_id" }` values directly from the selected choice's `value` without arithmetic; the worked example from A4 (Temporal Rainbow Breath Cycle, Speed=5, Breath Rate=4, Depth=70, Waveform=Smooth Sine) resolves to the expected concrete stage parameters |
| CE-04 | done | Integrate composite spec persistence via the A10 preset value store | CE-01, A10 preset value store seam | Client can write a `CompositeEffectSpec` document as an opaque string to a key path matching `composite_effects/<id>` through the preset service API; client can list and load composite specs from the same key space; the device stores and returns specs opaquely with no format awareness |
| CE-05 | done | Build a composite effect spec browser and selector | CE-01, CE-04, FX-35 | UI lists available composite effect specs by `displayName` with optional `description` and `tags` display; user can select a spec to apply to a segment; list sources from both device preset store and any client-bundled specs |
| CE-06 | doing | Build abstract parameter panel and apply-to-segment flow | CE-03, CE-05 | UI renders typed controls per abstract parameter descriptor type (Slider, Toggle, Select, Lookup); Lookup choices populate from `choices` or expand from `builtInType`; resolves abstract parameter values via CE-03 using `ms_per_tick` fetched from the control surface at resolution time; issues the resolved `effectStages[]` through the normal segment render mutation command without transmitting the composite spec identity |
| CE-07 | done | Build composite effect spec authoring and management UI | CE-05, CE-06, CE-04 | Users can create, view, edit, and delete composite effect specs conforming to the A4 schema; authoring UI validates specs on edit and surfaces errors per the CE-01 validation rules; completed specs can be saved to and deleted from the preset store `composite_effects/` key space |
| CE-08 | done | Add unit tests for expression evaluator and spec resolver | CE-02, CE-03 | Tests cover each operator with precedence and left-associativity, each built-in function, device constant substitution, Lookup ref passthrough, JSON literal passthrough, multi-target abstract parameter expressions across multiple stages, and the full worked example from A4; expression strings containing Lookup ids produce an explicit error rather than a silent substitution |

## Sequencing Notes

- Build and register the network-hosting modules before expecting transport-complete HTTP or DDP behavior.
- Treat `NET-01` through `NET-04` as the shared transport gate for any work that depends on live `HttpServerAdvanced` TCP listeners, accepted clients, or UDP peers rather than on PicoLED-local stubs.
- Treat `P5-18` as the bootstrap gate for the rest of the HTTP/web runtime track.
- Land transport-exposure metadata before building generated REST routes so HTTP and future DDP adapters share one catalog-driven control boundary.
- Treat render-state push as a projection problem, not a direct socket-write seam: `notifyPostRenderCallbacks()` should publish copy-on-write shared snapshots for transport-owned broadcasters rather than performing transport work on the render thread.
- Keep file-backed HTTP work aligned with the existing shared HTTP-library-compatible filesystem seam so host and firmware HTTP adapters do not grow a second Arduino-specific file path.
- Use websocket as the browser-facing push transport for live render-state streams; websocket does not host a request or reply control surface.
- Keep palette and effect web work blocked until the shared HTTP adapter and web runtime surfaces exist.
- Composite effect definition work (Phase G) is purely client-side; it requires no firmware or msgbus changes and can proceed in parallel with other Phase G-independent work once FX-35 is unblocked and the A10 preset store seam is available. The expression evaluator and resolver (CE-02/CE-03) and their tests (CE-08) can be built independently of the HTTP/web track being unblocked.
- Preserve serial-first parity and runtime metadata work in the source domain backlogs; this backlog starts where HTTP/web parity begins.

## Source Backlog Mapping

- [00-execution-backlog-seed.md](00-execution-backlog-seed.md) now owns the non-network execution spine and cross-cutting system work.
- [00-execution-backlog-seed.md](00-execution-backlog-seed.md) now also owns palette runtime, storage, diagnostics, smoke, and completion-gate work.
- [03-effects-implementation-backlog.md](03-effects-implementation-backlog.md) now owns effect runtime, registry, diagnostics, and module-lifecycle work.