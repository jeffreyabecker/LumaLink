# CQRS Contract Boundaries

## Purpose

This note defines where control-side contract DTOs should live in LumaLink and what must remain inside the executable control implementation.

The current architecture does not use the removed `src/msgbus/` runtime. Commands, queries, and read models should therefore stay transport-agnostic without assuming a generic message-bus layer exists underneath them.

This document complements:

- `docs/vision-plan/08-control-interfaces.md`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/07-web-and-http.md`

## The Boundary

There are three concerns that should stay separate.

### 1. Contract DTOs

These are the public control-model types that describe intent or projected state:

- commands
- queries
- read models
- schema metadata that belongs to the contract itself
- schema or state version fields where the contract requires them
- contract-owned validation expressed through owner-local JSON specs, shared spec aliases, or owner-local codecs

Contract DTOs may depend on value types that are part of the public contract. They must not depend on services, modules, transport adapters, or runtime registries.

### 2. Control Implementation

These are the executable application-layer pieces that apply policy and mutate state:

- command handlers
- query handlers
- control services
- business-rule validation that depends on live runtime or persisted owner state
- adapter registration and route wiring

Implementation code may depend on contract DTOs, but contract headers must not depend back on implementation types.

### 3. Transport Boundaries

These are adapter-owned request and response shapes used to expose the control model over HTTP or other future transports:

- HTTP payload mapping
- request parsing
- response serialization
- route registration
- browser-facing API manifests

Transport support code may reference contract DTOs, but transport wrappers should not become the place where domain contracts are defined.

## Current Rules

- Keep commands transport-agnostic. A command represents mutation intent, not actor identity, correlation ids, or HTTP framing.
- Keep queries transport-agnostic. A query represents requested read shape, not route metadata or adapter concerns.
- Keep read models client-facing. They should describe the projected state consumers need, not the internals of the owning service.
- Keep contract-owned payload validation in the owning spec, shared spec alias, or owner-local codec so decode, encode, and schema output stay aligned.
- Keep boundary-owned reconciliation rules and service-owned live-state checks outside the raw contract spec. Do not hide policy rules in generic transport metadata.
- Keep HTTP contract ownership explicit. Route semantics and browser API surfaces should be readable without reconstructing deleted runtime metadata.
- Keep effect and palette control metadata in control-boundary contract providers, not in runtime registration types or render-engine classes.
- Keep Effect Control Model and Palette Control Model as distinct contract families. Shared scalar or enum primitives are acceptable, but palette contracts must not be an aliasing reuse of effect-descriptor ownership.
- Keep authored-value policy split cleanly: contract metadata lives with the control boundary, while live coercion, defaulting, validation, and compilation policy lives with `SceneApplicationService` or a seam directly owned under it.

## Placement Guidance

- Contract DTOs belong under the owning control-contract area.
- Reusable contract primitives such as identifier or preset-key specs should live next to the owning domain or shared source seam, not in transport adapters.
- Effect and palette catalog descriptors should be emitted from Scene/control-side contract providers rather than reconstructed from runtime registration metadata.
- Control services and handlers belong under the owning runtime or service area.
- Transport-specific request and response helpers belong next to the adapter that uses them.
- HTTP adapters should prefer structured parse failures from `parserErrorResponse(...)` for spec-validation errors and reserve handwritten `problemResponse(...)` branches for boundary-owned or service-owned outcomes.
- Shared helper code should be introduced only when it serves a current repeated need, not as a speculative replacement for the removed msgbus runtime.

## Review Checklist

When adding or editing a control contract, verify the following:

- The DTO can be understood without reading adapter code.
- The DTO does not depend on HTTP, websocket, serial, or module lifecycle types.
- Contract validation lives with the owning spec or codec, and policy validation stays with the owner that can explain the runtime rule.
- Transport serialization is explicit and local to the active boundary.
- The change does not reintroduce generic runtime metadata as an implicit source of API behavior.

