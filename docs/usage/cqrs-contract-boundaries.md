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

Contract DTOs may depend on value types that are part of the public contract. They must not depend on services, modules, transport adapters, or runtime registries.

### 2. Control Implementation

These are the executable application-layer pieces that apply policy and mutate state:

- command handlers
- query handlers
- control services
- owner-side validation helpers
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
- Keep validation near the owning control service or adapter boundary. Do not hide policy rules in generic transport metadata.
- Keep HTTP contract ownership explicit. Route semantics and browser API surfaces should be readable without reconstructing deleted runtime metadata.

## Placement Guidance

- Contract DTOs belong under the owning control-contract area.
- Control services and handlers belong under the owning runtime or service area.
- Transport-specific request and response helpers belong next to the adapter that uses them.
- Shared helper code should be introduced only when it serves a current repeated need, not as a speculative replacement for the removed msgbus runtime.

## Review Checklist

When adding or editing a control contract, verify the following:

- The DTO can be understood without reading adapter code.
- The DTO does not depend on HTTP, websocket, serial, or module lifecycle types.
- Policy validation lives with the owner that can explain it.
- Transport serialization is explicit and local to the active boundary.
- The change does not reintroduce generic runtime metadata as an implicit source of API behavior.

