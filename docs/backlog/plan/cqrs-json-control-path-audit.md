# CQRS JSON Control Path Audit

## Purpose

This note captures the current PicoLED control-path shape before any simplification decision is made.

It exists to support `JQ-01` in [../task-lists/04-cqrs-json-simplification-backlog.md](../task-lists/04-cqrs-json-simplification-backlog.md).

## Current Runtime Path

For the serial adapter, the current request flow is:

1. Transport JSON is parsed into a `JsonDocument` in [../../src/modules/serial_control/SerialControlAdapter.cpp](../../src/modules/serial_control/SerialControlAdapter.cpp).
2. That document is converted into `ControlRequestEnvelope` in [../../src/control/support/ControlSupport.h](../../src/control/support/ControlSupport.h).
3. The envelope stores payload data as `payloadJson` text.
4. The dispatcher reparses `payloadJson` into a typed command or query in [../../src/control/ControlDispatcher.h](../../src/control/ControlDispatcher.h).
5. The command or query bus executes a typed handler via [../../src/control/CommandBus.h](../../src/control/CommandBus.h) or [../../src/control/QueryBus.h](../../src/control/QueryBus.h).
6. Services such as [../../src/control/services/SystemControlService.cpp](../../src/control/services/SystemControlService.cpp) run semantic validation and mutation/query logic.
7. Responses are wrapped back into `ControlResponseEnvelope` and serialized to JSON again.

The important observation is that JSON parsing does not happen only once at the transport boundary. The current design parses transport JSON, stores nested payload as text, and then reparses that payload into typed CQRS contracts.

## Where the Current Model Pays Extra Cost

### 1. Contract types own too many responsibilities

Representative contract headers such as:

- [../../src/control/contracts/system/SystemControlContracts.h](../../src/control/contracts/system/SystemControlContracts.h)
- [../../src/control/contracts/palette/PaletteControlContracts.h](../../src/control/contracts/palette/PaletteControlContracts.h)
- [../../src/control/contracts/catalog/ControlCatalogContracts.h](../../src/control/contracts/catalog/ControlCatalogContracts.h)

currently bundle together:

- contract fields,
- `TypeKey`,
- JSON schema metadata,
- `fromJsonObject(...)`,
- `toJsonObject()`,
- temporary `JsonDocument` storage.

This means a "DTO" is not just a DTO. It is also a codec object and schema registry entry.

### 2. Structural validation is spread across multiple layers

The repo currently uses several structural gates:

- schema metadata on contracts,
- `fromJsonObject(...)` defaulting and field extraction,
- adapter parse failures,
- dispatcher payload parse failures,
- service-layer validators.

This is not all bad, but the ownership is blurry. The same request shape concerns can be partially enforced by schema, partially by parsing behavior, and partially by validation code.

### 3. Simple commands and queries still require bespoke types

Even small shapes such as system state apply/query and empty catalog queries still need dedicated types, schema strings, and codec methods.

This cost is easy to justify for stable read models, but it is less obviously justified for every small command/query request shape.

### 4. The envelope model currently forces payload reserialization/reparsing

`ControlRequestEnvelope` is transport-friendly, but `payloadJson` means the dispatcher is working from an encoded payload string rather than a retained JSON view or a pre-decoded contract instance.

That increases flexibility across adapters, but it is a real source of duplicate work and complexity.

## Where Typed Contracts Still Pay Off

The current model still has real benefits that should not be dismissed casually.

### Typed handler boundaries

The buses in [../../src/control/CommandBus.h](../../src/control/CommandBus.h) and [../../src/control/QueryBus.h](../../src/control/QueryBus.h) give handlers explicit input and output types. This keeps business logic from becoming JSON field-walking code.

### Stable read models

Versioned read models with `schemaVersion` and `stateVersion` are a strong fit for typed contracts. They are part of the client-facing projection surface and benefit from explicit structure.

### Contract catalog metadata

The control catalog path uses typed contract metadata to publish stable ids and request/response schemas. That is valuable for discovery and future adapter parity.

### Test ergonomics in business logic

Service-level tests are generally easier to read when they can assert on typed command and read-model objects instead of manually constructing ad hoc JSON payloads.

## Where Typed Contracts Look Overbuilt

The current design appears to overpay in these areas:

- empty or tiny query DTOs,
- command DTOs whose only real purpose is field extraction from JSON,
- embedded `JsonDocument` members used only to support `toJsonObject()`,
- duplicated schema/parse/default behavior on highly repetitive contract families.

## Three Candidate Models

### 1. Keep the current typed-contract model

Benefits:

- strongest compile-time contract surface,
- clean typed handlers,
- easy catalog/schema publication.

Costs:

- highest DTO/codecs/schema boilerplate,
- duplicate parse/validation ownership remains unless further cleaned up,
- transport edge continues to reparse payloads.

### 2. Hybrid model: typed business contracts with external codecs

Benefits:

- preserves typed handlers and typed read models,
- allows contract types to stop owning schema and serialization state directly,
- gives structural validation a clearer home at adapter/dispatcher edge,
- likely captures most of the simplification win without rewriting the buses.

Costs:

- still keeps some number of typed command/query/read-model types,
- requires a refactor of contract concepts and schema publication helpers.

### 3. JSON-owned command flow

Benefits:

- lowest command DTO count,
- easiest short-term path for volatile request shapes,
- potentially simpler adapter-to-dispatch plumbing.

Costs:

- pushes JSON ownership/lifetime deeper into the core,
- weakens typed handler boundaries,
- risks merging structural and semantic validation back together,
- makes read-model symmetry and query typing less clean.

## Initial Assessment

At current repo shape, the biggest issue is not that PicoLED uses typed CQRS contracts.

The bigger issue is that the current typed contracts also carry codec, schema, and temporary-document responsibilities.

That points toward the hybrid model as the most promising default candidate for the next prototype cycle.

The JSON-owned model should still be prototyped for one representative command so the decision is evidence-based, but it should be treated as an alternative to beat rather than the assumed destination.

## Suggested Next Questions

`JQ-02` should answer the following explicitly:

1. Which validation rules are purely structural and should stop living in handlers?
2. Which validation rules are semantic/business and should remain in services?
3. Should `ControlRequestEnvelope` retain payload text, retain a JSON document/view, or hand off a pre-decoded contract object?
4. Which parts of `P1-07` actually require typed commands, and which only require typed read models plus schema publication?