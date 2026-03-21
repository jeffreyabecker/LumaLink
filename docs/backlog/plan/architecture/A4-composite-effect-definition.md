# A4 — Composite Effect Definition Specification

## Objective

Define a specification format that lets clients describe named, multi-stage effects as abstract, user-friendly compositions of the underlying effect-and-overlay layer stack.

The purpose is to let a client present something like **"Temporal Rainbow Breath Cycle"** to a user with abstract settings such as _Speed_, _Breath Rate_, and _Breath Depth_, while the backend render pipeline remains wholly agnostic of how those abstract settings map to the underlying `colorloop` source effect, `intensity_in_time` overlay, parameter ids, and unit domains.

---

## Design Principles

- **Backend is unchanged.** The render pipeline applies an ordered `effectStages[]` list regardless of whether that list originated from a direct parameter mutation or from a client resolving a composite effect spec. No composite-effect parsing or evaluation crosses into the render domain.
- **The spec is a control-side concept.** `CompositeEffectSpec` documents live in configuration storage and are consumed by clients. The render task has no knowledge of them.
- **Parameters are literal or expression.** Each stage parameter value is either a JSON literal (fixed) or an expression string that references abstract parameters by id. There is no separate fixed vs. binding concept.
- **A single abstract parameter may appear in multiple expressions.** A "Depth" control can simultaneously drive `maximum_level` upward and `minimum_level` downward by appearing in both parameters' expressions.
- **Expression evaluation is client-side.** The device stores and transmits specs as authored; clients evaluate expressions at resolution time with the concrete abstract parameter values substituted.
- **The spec is serializable as JSON** and can be hosted by the device's catalog or stored client-side in the A10 preset value store.

---

## Scope

- Composite effect spec schema and field semantics.
- Abstract parameter descriptors and types.
- Stage parameter model and expression evaluation.
- Stage specs within a composite definition.
- How specs enter and are queried from the device catalog.
- Client-side resolution flow (spec → segment effect stage list command).
- Type sketches for the control layer.
- Worked example: Temporal Rainbow Breath Cycle.

## Non-Goals

- Backend changes to `RenderPipeline`, `EffectManager`, or effect/overlay instances.
- Runtime-side composite effect parsing or execution.
- New effect or overlay implementations.
- Shipped or default composite effect definitions.
- Multi-source blend graphs or node-editor style effect routing.

---

## Core Concepts

### Composite Effect Spec

A **Composite Effect Spec** is a named, versioned document that describes:

1. A human-readable identity: `id`, `displayName`, optional `description` and `tags`.
2. An ordered list of **Stage Specs** — one entry per effect layer in the composition.
3. An ordered list of **Abstract Parameter Descriptors** — the user-visible controls exposed by the composite.

The spec is a template. Applying it means the client resolves abstract parameter values into a concrete `effectStages[]` list and issues the normal segment render mutation command.

### Abstract Parameter Descriptor

An **Abstract Parameter Descriptor** defines one user-facing control:

| Field           | Description |
|-----------------|-------------|
| `id`            | Stable identifier referenced in expressions and refs (e.g., `"speed"`) |
| `displayName`   | User-visible label (e.g., `"Speed"`) |
| `type`          | `Slider`, `Toggle`, `Select`, or `Lookup` |
| `minValue`      | _(Slider/Select only)_ Minimum value in the abstract domain |
| `maxValue`      | _(Slider/Select only)_ Maximum value in the abstract domain |
| `defaultValue`  | _(Slider/Select/Toggle)_ Default value in the abstract domain |
| `choices`       | _(Lookup only)_ Ordered array of `LookupChoice` entries |
| `defaultChoice` | _(Lookup only)_ Index into `choices` for the default selection |
| `unit`          | Optional display-unit label (e.g., `"bpm"`, `"%"`) |
| `icon`          | Optional icon token hint for UI |

**Slider / Toggle / Select** parameters produce numeric values in the domain defined by `minValue`/`maxValue`. Expressions referencing these parameters are responsible for converting to the backend integer domain.

**Lookup** parameters let the user choose from a named set of options; each option carries an explicit value that may be a string or a number. The resolved value is substituted directly into a stage parameter — it cannot be used in arithmetic expressions. A `LookupChoice` has two fields:

| Field         | Description |
|---------------|-------------|
| `displayName` | User-visible label for this choice (e.g., `"Sine"`) |
| `value`       | The concrete value passed to the backend: a string or a number (e.g., `"sine"` or `3`) |

A Lookup parameter is referenced in a stage parameter map using a `{ "ref": "param_id" }` object rather than an `{ "expr": "..." }` object so the client knows to substitute the selected choice value directly without evaluating arithmetic.

### Stage Parameters and Expressions

Each stage declares a single `parameters` map: `paramId → value`. A value may be:

- **A JSON literal** — a number, boolean, or string. Used as-is. Literal strings represent named enum selections (e.g. `"sine"`, `"hold_minimum"`).
- **An expression object** — `{ "expr": "<expression>" }`. Evaluated by the client at resolution time, with Slider/Toggle/Select abstract parameter ids substituted by their current numeric values. The result is rounded to the nearest integer and clamped to the valid backend domain for the target parameter.
- **A ref object** — `{ "ref": "<param_id>" }`. Used with Lookup abstract parameters. The client substitutes the selected choice's `value` (string or number) directly without any arithmetic evaluation. Use this form whenever an abstract parameter may resolve to a string.

Expression syntax is intentionally minimal: Slider/Toggle/Select abstract parameter ids, numeric literals, and the arithmetic operators `+`, `-`, `*`, `/`. Operator precedence follows standard rules; parentheses are supported. Lookup parameter ids must not appear inside `expr` strings; use `{ "ref": "..." }` for those.

Example expressions:

| Expression | Meaning |
|------------|---------|
| `"speed * -3800 + 42000"` | Inverts speed (1–10) into a tick-span rate |
| `"breath_depth * 655"` | Scales 0–100% depth into 0–65535 maximum level |
| `"breath_depth * -328 + 32768"` | Derives a receding floor from depth |

The result is clamped to the valid backend domain for the target parameter. Because the backend operates on integer domains (see `A4-effects-normalized-parameter-domains.md`), expressions should be authored so the computed result is a valid integer in the target range.

### Stage Spec

A **Stage Spec** describes one entry in the composite's ordered stage list:

| Field        | Description |
|--------------|-------------|
| `stageIndex` | Explicit ordinal; matches position in `stages[]` |
| `effectId`   | Backend effect or overlay id (e.g., `"colorloop"`, `"intensity_in_time"`) |
| `parameters` | Map of `paramId → value`, where each value is a JSON literal or an expression object |

Index 0 is always a source (fill/motion) stage; higher indices are overlays. This is consistent with the segment multi-effect composition model (A4-segment-multi-effect-composition.md).

---

## JSON Schema (Informal)

```json
{
  "id": "temporal_rainbow_breath",
  "displayName": "Temporal Rainbow Breath Cycle",
  "description": "Full-spectrum hue rotation modulated by a smooth breathing intensity envelope.",
  "tags": ["ambient", "slow"],
  "version": 1,

  "abstractParameters": [
    {
      "id": "speed",
      "displayName": "Speed",
      "type": "Slider",
      "minValue": 1,
      "maxValue": 10,
      "defaultValue": 5,
      "unit": null,
      "icon": "gauge"
    },
    {
      "id": "breath_rate",
      "displayName": "Breath Rate",
      "type": "Slider",
      "minValue": 1,
      "maxValue": 10,
      "defaultValue": 4,
      "unit": "bpm",
      "icon": "wave"
    },
    {
      "id": "breath_depth",
      "displayName": "Breath Depth",
      "type": "Slider",
      "minValue": 0,
      "maxValue": 100,
      "defaultValue": 70,
      "unit": "%",
      "icon": "expand"
    },
    {
      "id": "waveform",
      "displayName": "Waveform",
      "type": "Lookup",
      "defaultChoice": 0,
      "choices": [
        { "displayName": "Smooth Sine",   "value": "sine" },
        { "displayName": "Sharp Triangle","value": "triangle" },
        { "displayName": "Hard Square",   "value": "square" }
      ],
      "icon": "wave"
    }
  ],

  "stages": [
    {
      "stageIndex": 0,
      "effectId": "colorloop",
      "parameters": {
        "scale_palette": false,
        "phase_rate": { "expr": "speed * -3800 + 42000" }
      }
    },
    {
      "stageIndex": 1,
      "effectId": "intensity_in_time",
      "parameters": {
        "background_mode": "hold_minimum",
        "phase_offset_fraction": 0,
        "waveform": { "ref": "waveform" },
        "cycle_rate": { "expr": "breath_rate * -3000 + 35000" },
        "maximum_level": { "expr": "breath_depth * 655" },
        "minimum_level": { "expr": "breath_depth * -328 + 32768" }
      }
    }
  ]
}
```

### Worked Example: Temporal Rainbow Breath Cycle

The spec above resolves as follows for a user who sets Speed=5, Breath Rate=4, Depth=70, Waveform=Smooth Sine (choice index 0):

**Stage 0 — colorloop:**

- `phase_rate`: expr `speed * -3800 + 42000` → `round(5 × −3800 + 42000) = 23000` ticks (moderate rotation speed)
- `scale_palette`: literal `false`

**Stage 1 — intensity_in_time:**

- `cycle_rate`: expr `breath_rate * -3000 + 35000` → `round(4 × −3000 + 35000) = 23000` ticks (moderate breath period)
- `maximum_level`: expr `breath_depth * 655` → `round(70 × 655) = 45850` (~70% peak brightness)
- `minimum_level`: expr `breath_depth * -328 + 32768` → `round(70 × −328 + 32768) = 9808` (~15% floor)
- `waveform`: ref `waveform` → choice 0 value `"sine"` (substituted directly)
- `background_mode`, `phase_offset_fraction`: literals `"hold_minimum"`, `0`

The render pipeline receives this as a normal two-stage `effectStages[]` assignment. It has no awareness that a composite spec was involved.

---

## Resolution Flow

When a client applies a composite effect spec to a segment:

1. **Obtain the spec** — fetch from device catalog or local client storage.
2. **Collect abstract parameter values** — from user input or fall back to `defaultValue` per descriptor.
3. **Resolve each stage** — for each stage spec:
   a. Start with an empty parameter map.
   b. For each entry in `parameters`:
      - JSON literal → copy as-is.
      - `{ "expr": "..." }` → evaluate the expression with the current Slider/Toggle/Select abstract parameter values substituted, round to the nearest integer, and clamp to the backend domain.
      - `{ "ref": "param_id" }` → look up the referenced Lookup parameter's currently selected choice and copy its `value` (string or number) as-is.
4. **Construct the effect stage list** — produce an ordered `effectStages[]` using the resolved parameter maps and the `effectId` from each stage spec.
5. **Issue the segment render mutation command** — same CQRS command path used for any other segment effect stage list change.

The render pipeline receives a fully-resolved effect stage list. The composite spec identity is not transmitted in the command.

---

## Catalog Model

### Device-Hosted Catalog

The device may host a composite effect catalog under a dedicated control/query surface. Suggested operations:

| Operation | Description |
|-----------|-------------|
| Query: list | Returns `id`, `displayName`, `tags`, `version` for all registered specs |
| Query: get by id | Returns the full spec document for one id |
| Command: upsert | Registers a new spec or replaces an existing one with the same id |
| Command: delete | Removes a spec by id |

This catalog is independent of the effect registry, overlay registry, and palette catalog. It describes client-authored compositions, not backend algorithms.

### Storage

Specs are stored as JSON documents under a dedicated filesystem path (e.g., `config/composite_effects/`). The catalog module owns reading, writing, and listing. Rules:

- One document per spec, identified by the spec's `id` field.
- Spec ids must be unique within the catalog.
- The catalog is read and queried from Core 0 only; no composite-effect content reaches the render task.

### Client-Only Usage

Clients that prefer to own all composite spec data may keep specs entirely client-side using the A10 preset value store (key paths like `composite_effects/temporal_rainbow_breath`). In that case no device-side catalog is needed; the resolution flow above is unchanged.

---

## C++ Type Sketch (Control Layer Only)

These types belong in the control/contract boundary. They are not render-domain types and must not leak into render headers.

```cpp
enum class AbstractParamType : uint8_t
{
    Slider,
    Toggle,
    Select,
    Lookup,
};

/// One named option in a Lookup abstract parameter.
/// value is either a string (backend enum name) or an integer.
using LookupValue = std::variant<std::string, int32_t>;

struct LookupChoice
{
    std::string_view displayName;
    LookupValue      value;
};

struct AbstractParameterDescriptor
{
    std::string_view id;
    std::string_view displayName;
    AbstractParamType type          = AbstractParamType::Slider;
    int32_t           minValue      = 0;         // Slider / Select only
    int32_t           maxValue      = 100;        // Slider / Select only
    int32_t           defaultValue  = 50;         // Slider / Select / Toggle
    std::vector<LookupChoice> choices;            // Lookup only
    uint8_t           defaultChoice = 0;          // Lookup only — index into choices
    std::string_view  unit;
    std::string_view  icon;
};

/// Wraps an expression string to distinguish it from a literal string (enum name).
struct CompositeExpression { std::string source; };

/// Direct substitution of a Lookup abstract parameter's selected choice value.
struct CompositeRef { std::string_view abstractParamId; };

/// A stage parameter value: a literal int, bool, or enum string,
/// an arithmetic expression over numeric abstract params,
/// or a direct ref to a Lookup abstract parameter.
using CompositeParamValue = std::variant<int32_t, bool, std::string, CompositeExpression, CompositeRef>;

struct CompositeStageSpec
{
    uint8_t                                                  stageIndex;
    std::string_view                                         effectId;
    std::vector<std::pair<std::string, CompositeParamValue>> parameters;
};

struct CompositeEffectSpec
{
    std::string_view                            id;
    std::string_view                            displayName;
    std::string_view                            description;
    uint32_t                                    version = 1;
    std::vector<AbstractParameterDescriptor>    abstractParameters;
    std::vector<CompositeStageSpec>             stages;
};
```

Note: `std::string` in `CompositeParamValue` represents a literal enum string (e.g. `"sine"`), while `CompositeExpression` holds an expression source to be evaluated over numeric abstract params, and `CompositeRef` signals direct value substitution from a Lookup parameter. The concrete expression evaluation semantics and ref resolution are the client's responsibility and should be documented alongside the client SDK.

---

## Authoring Notes

### Understanding the Domain Transform

The backend uses these integer domains for effect parameters (see `A4-effects-normalized-parameter-domains.md`):

- **Phase / intensity fractions:** `0..65535` (`uint16_t` normalized, 0 = 0%, 65535 = 100%)
- **Rate / tick span:** `uint32_t` — larger values mean slower animation; the exact range is per-effect
- **Enum selections:** integer index or named string, depending on the effect descriptor

A user-facing speed slider (1..10, higher = faster) targeting a tick-span rate (higher = slower) must produce a decreasing output in the expression. Example expression `"speed * -3800 + 42000"`:

| speed | backend tick rate |
|-------|-------------------|
| 1     | 38 200            |
| 5     | 23 000            |
| 10    | 4 200             |

### Multi-Target Expressions

One abstract parameter id may appear in multiple expression strings — targeting different stage parameters on the same stage, different stages, or both. A single "Depth" parameter driving both `maximum_level` and `minimum_level` on an intensity overlay is a typical multi-target pattern.

### Validation Responsibilities

Clients authoring or importing specs should validate:

- `stageIndex` values are unique and form a contiguous zero-based sequence.
- Every abstract parameter id referenced in an `expr` or `ref` exists in `abstractParameters`.
- `expr` strings reference only Slider/Toggle/Select parameter ids, numeric literals, and arithmetic operators. Lookup ids must not appear in `expr` strings.
- `ref` objects reference only Lookup parameter ids.
- Index 0 uses a source-stage effect id; higher indices use overlay effect ids.
- Every Lookup parameter has at least one choice, and `defaultChoice` is a valid index into `choices`.

The device catalog upsert command should perform the same validation and reject malformed specs.

---

## Relationship to Other Documents

| Document | Relationship |
|----------|-------------|
| `A4-segment-multi-effect-composition.md` | Defines the `effectStages[]` ordered stage model that composite resolution targets |
| `A4-effects-normalized-parameter-domains.md` | Authoritative reference for concrete parameter ids and backend integer domains |
| `A4-rendering-domain-effects-and-palettes.md` | Rendering pipeline ownership model; unchanged by this spec |
| `A10-client-preset-value-store.md` | Alternative storage path for clients that keep specs entirely client-side |
| `docs/vision-plan/06-rendering-and-effects.md` | Authoritative rendering pipeline; this spec requires no changes to it |
