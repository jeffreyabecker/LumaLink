# Control Plane Validation Requirements Capture

Purpose: capture the logical business requirements currently hidden inside the existing msgbus validation and dispatch system so the control-plane removal backlog can delete that runtime without silently dropping behavior.

This note satisfies `RESET-02` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Scope

This note covers requirements currently enforced or implied by:

- `src/msgbus/MessageBusTypes.h`
- `src/msgbus/MessageBus.h`
- `src/msgbus/system/SystemControlMessageRegistration.h`
- `src/msgbus/rendering/RenderingMessageRegistration.h`
- `src/msgbus/rendering/RenderingJsonSupport.h`
- `src/msgbus/presets/PresetValueMessageRegistration.h`
- `src/msgbus/palettes/PaletteCatalogMessageRegistration.h`
- `src/msgbus/effects/EffectCatalogMessageRegistration.h`
- `src/msgbus/control/ControlCatalogMessages.h`
- `modules/serial_control/firmware/SerialControlModule.cpp`
- `src/kernel/PresetValueStore.h`

This note intentionally separates three kinds of rules:

- durable business or policy rules that must survive runtime removal,
- transport or adapter readiness rules that must be accounted for during teardown,
- old-shape scaffolding that should not be preserved by inertia.

## Cross-Cutting Findings

### Durable requirements

- Control writes should continue to reject malformed or mistyped fields rather than silently coercing invalid payloads.
- Domain mutations should continue to expose machine-readable failure reasons for invalid payloads, unsupported operations, and rejected writes.
- Readiness is part of the observable contract for some domains. A store or control surface that is not initialized currently returns a domain-specific unavailable failure rather than behaving as an empty success.
- Validation rules should remain transport-independent. The same semantic constraints currently apply whether the request originates from HTTP, serial, or another msgbus caller.

### Teardown-sensitive but not necessarily long-term rules

- The old runtime requires JSON-object payloads when a message schema exists.
- The old runtime promotes one normalized top-level error code family such as `MSG_PAYLOAD_INVALID`, `MSG_REQUEST_INVALID`, and `MSG_RESPONSE_INVALID`.
- Serial ingress currently requires one JSON object envelope per framed message.

These rules matter during teardown because callers may still depend on them, but they do not by themselves justify carrying the same runtime or envelope model into a future replacement design.

### Rules that look like infrastructure, not business policy

- Control-catalog transport-binding metadata shape.
- Built-in catalog request and response schema exposure.
- Msgbus request-envelope conventions such as `payload` placement and top-level `messageId` fallback behavior.
- Serial framing details such as message-id line, JSON line, and `\r\n.\r\n` terminator handling.

These should be treated as removable runtime scaffolding unless a future replacement backlog deliberately chooses equivalent behavior.

## Domain Requirements To Preserve Or Deliberately Replace

### 1. System domain

Current durable rules:

- Global light state accepts only `on` or `off`.
- Global light state payloads reject extra fields.
- Global brightness requires an integer payload field.
- Global brightness rejects extra fields.
- Global brightness must remain within the supported color-component range, currently `0..Color::MaxComponent`.
- Runtime shutdown is not unconditional. It may be unsupported when no runtime control surface exists, and it may be rejected if the runtime control surface refuses the orderly-shutdown request.

Current read-model assumptions worth preserving unless deliberately changed:

- Global light snapshot reports power state, brightness, brightness min and max, and optional transition information.
- Hardware snapshot projects stable resource-type and owner labels rather than raw enum values.

### 2. Rendering domain

Current durable rules:

- Output creation requires an `output` object payload.
- Output removal requires an `outputKey` string.
- Segment-definition creation requires a `segment` object payload.
- Segment-definition and segment-state point lookups or deletions require a `segmentKey` string.
- Segment render mode accepts only `off`, `effect`, or `external`.
- Segment enabled state requires a boolean `enabled` field.
- Palette updates require a string `paletteSource`.
- Palette-parameter collections, when present, must be arrays.
- Effect-stage updates require a non-negative integer `stageIndex` and an `effectStage` object.
- Bulk effect-stage replacement requires an `effectStages` array.
- Direct display updates require a `colors` string using the declared display encoding format.

Current encoded-display rules that must not be lost accidentally:

- Display color payloads use the format `<component-order><bit-depth>:<base64>`.
- Component order may only use `r`, `g`, `b`, `c`, and `w`.
- Component order cannot be empty or repeat components.
- Bit depth is limited to `8` or `16`.
- Base64 payloads reject invalid characters, invalid padding, and invalid trailing bits.
- Decoded byte length must match the declared component layout exactly.

Current behavioral assumptions that should be preserved or explicitly redesigned later:

- Rendering state payloads are sparse and keyed by `segmentKey`.
- Segment-state activation and removal operate on existing segment identity rather than anonymous transient state.
- Ordered effect stages are meaningful and stage index is part of the public mutation model.
- Render-state parameter values currently permit boolean, string, integer, and floating-point shaped values.

### 3. Presets domain

Current durable rules:

- Preset keys must be non-empty strings when used as concrete keys.
- Preset keys must satisfy `PresetValueStore::validateKey(...)`.
- Preset key length is capped by `PresetValueStore::MaxKeyLength`.
- Prefix filters cannot start with `/` or `\\`.
- Prefix filters cannot contain empty path segments.
- Prefix filters cannot contain `.` or `..` path segments.
- Supported preset-key characters are restricted to letters, digits, `.`, `_`, and `-`.
- Preset values must be non-empty strings for set operations.
- Preset values must not exceed `PresetValueStore::MaxValueBytes`.
- Preset reads and writes currently fail with explicit `PRESET_STORE_UNAVAILABLE` errors when the store is not initialized.

Current behavioral assumptions worth preserving unless deliberately changed:

- Missing preset values are surfaced as `found = false` in read models, not as hard query failures.
- Write and delete failures are modeled as persistence failures, not generic success with silent no-op behavior.

### 4. Palette and effect catalog domains

Current durable rules:

- Palette catalog queries currently fail explicitly when the palette store is not initialized.
- Palette catalog entries expose stable palette ids, display names, and parameter descriptors.
- Effect catalog entries expose stable effect ids, display names, source-module attribution, descriptions, tags, and parameter descriptors.

These are mostly read-model and readiness rules rather than heavy validation rules, but they are still part of current control-plane behavior and should be either preserved or intentionally replaced.

### 5. Control catalog and transport metadata

Current behavior to document but not preserve by default:

- Each registered message can advertise request schema, response schema, and transport bindings.
- Transport bindings describe transport id, binding kind, address template, success semantic, and parameter mapping metadata.
- The built-in control catalog acts as a runtime discovery surface for browser and adapter code.

Removal implication:

- A future replacement backlog must decide which discovery responsibilities still matter after control-catalog removal, but this backlog should not preserve the old catalog metadata model automatically.

### 6. Serial adapter seam

Current transport assumptions to account for during removal:

- Serial ingress currently ignores invalid JSON frames after logging a warning.
- Serial ingress requires the decoded envelope to be a JSON object.
- Serial replies echo either the response `messageId` or the request message id.
- Serial behavior today is tightly coupled to `dispatchToJsonDocument(...)` and the old message envelope shape.

Removal implication:

- These are adapter-shape rules, not core business rules. They must be accounted for during teardown and caller impact analysis, but they do not justify preserving the old serial protocol or msgbus envelope model.

## What The Follow-On Replacement Backlog Must Explicitly Rehome

- Global power-state enum and brightness-range rules.
- Rendering mutation shape and validation rules, especially render-mode enum, stage index handling, palette parameter arrays, and display-color encoding constraints.
- Preset key safety rules and value-size limits.
- Store readiness and unavailable-error behavior where callers currently rely on it.
- Read-model guarantees for effect and palette catalog entries if those flows remain supported.

## What Can Be Deleted Without Recreating The Same Architecture

- Built-in control-catalog metadata schemas and transport-binding descriptors.
- Generic msgbus request-envelope requirements.
- The current normalized msgbus top-level error code family, unless a replacement transport layer explicitly wants the same outward contract.
- Serial frame terminator and message-envelope details.

## Recommended Follow-On Artifacts

- A domain-by-domain replacement backlog that decides where each preserved rule moves after msgbus removal.
- A consumer-impact note mapping which browser, HTTP, and tool callers currently depend on readiness errors, catalog discovery, or msgbus envelope conventions.
- A test plan that keeps the preserved rules observable after teardown.