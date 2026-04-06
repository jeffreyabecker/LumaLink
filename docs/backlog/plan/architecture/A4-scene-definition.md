# A4 — Scene Definition Specification

## Objective

Define a specification format that lets clients describe named Scenes as abstract, user-friendly compositions of the underlying palette selection, palette settings, and effect-and-overlay stage stack.

The purpose is to let a client present something like **"Temporal Rainbow Breath Cycle"** to a user with abstract settings such as _Speed_, _Breath Rate_, and _Breath Depth_, while the backend render pipeline remains wholly agnostic of how those abstract settings map to the underlying palette source, palette parameter ids, `colorloop` source effect, `intensity_in_time` overlay, and concrete unit domains.

---

## Design Principles

- **Backend is unchanged.** The render pipeline still consumes normal configured render-state mutations: `paletteSource`, `paletteParameters`, and an ordered `effectStages[]` list. No Scene-spec parsing or evaluation crosses into the render domain.
- **The spec is a control-side concept.** `SceneSpec` documents live in configuration storage and are consumed by clients. The render task has no knowledge of them.
- **Resolved values use one shared grammar.** Palette parameters and stage parameters both use JSON literals, arithmetic expressions, and Lookup refs rather than separate fixed-vs-binding shapes.
- **A single abstract parameter may appear in multiple expressions.** A "Depth" control can simultaneously drive `maximum_level` upward and `minimum_level` downward by appearing in both parameters' expressions.
- **Expression evaluation is client-side.** The device stores and transmits specs as authored; clients evaluate expressions at resolution time with the concrete abstract parameter values substituted.
- **The spec is serializable as JSON** and can be hosted by the device's catalog or stored client-side in the A10 preset value store.

---

## Scope

- Scene spec schema and field semantics.
- Abstract parameter descriptors and types.
- Stage parameter model and expression evaluation.
- Optional palette selection and palette-setting specs within a Scene definition.
- Stage specs within a Scene definition.
- Storage via the A10 preset value store.
- Client-side resolution flow (spec → segment palette intent plus effect stage command path).
- Worked example: Temporal Rainbow Breath Cycle.

## Non-Goals

- Backend changes to `RenderPipeline`, `EffectManager`, or effect/overlay instances.
- Runtime-side Scene-spec parsing or execution.
- New effect or overlay implementations.
- Shipped or default Scene definitions.
- Multi-source blend graphs or node-editor style effect routing.

---

## Core Concepts

### Scene Spec

A **Scene Spec** is a named, versioned document that describes:

1. A human-readable identity: `id`, `displayName`, optional `description` and `tags`.
2. An optional **Palette Spec** — the palette source and palette settings applied with the Scene.
3. An ordered list of **Stage Specs** — one entry per effect layer in the composition.
4. An ordered list of **Abstract Parameter Descriptors** — the user-visible controls exposed by the Scene.

The spec is a template. Applying it means the client resolves abstract parameter values into concrete `paletteSource`, `paletteParameters`, and `effectStages[]` values and issues the normal segment render mutation command(s).

### Palette Spec

A **Palette Spec** describes the segment palette intent that accompanies the Scene. It targets the same configured render-state surface the runtime already owns: one `paletteSource` string plus zero or more explicit `paletteParameters`.

| Field        | Description |
|--------------|-------------|
| `source`     | Optional palette source selector. May be a literal string or a ref object. The resolved value must be a palette source string accepted by the normal render-state contract, such as a registered palette id or an inline stops string. |
| `parameters` | Optional map of `paramId → value`, where each value follows the same literal / expr / ref rules used by stage parameters. |

If the `palette` block is omitted, the Scene leaves palette selection and palette settings unchanged and only resolves stage data. If the `palette` block is present, the client resolves it alongside the stages and applies both as one logical Scene activation.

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

**Lookup** parameters let the user choose from a named set of options; each option carries an explicit value that may be a string or a number. The resolved value is substituted directly into a palette field or parameter map entry; it cannot be used in arithmetic expressions. A `LookupChoice` has two fields:

| Field         | Description |
|---------------|-------------|
| `displayName` | User-visible label for this choice (e.g., `"Sine"`) |
| `value`       | The concrete value passed to the backend: a string or a number (e.g., `"sine"` or `3`) |

A Lookup parameter is referenced in a palette field or parameter map using a `{ "ref": "param_id" }` object rather than an `{ "expr": "..." }` object so the client knows to substitute the selected choice value directly without evaluating arithmetic.

### Palette and Stage Values

Both palette parameters and stage parameters use the same value grammar. A value may be:

- **A JSON literal** — a number, boolean, or string. Used as-is. Literal strings represent named enum selections or palette ids/stop strings.
- **An expression object** — `{ "expr": "<expression>" }`. Evaluated by the client at resolution time, with Slider/Toggle/Select abstract parameter ids substituted by their current numeric values. The result is rounded to the nearest integer and clamped to the valid backend domain for the target parameter.
- **A ref object** — `{ "ref": "<param_id>" }`. Used with Lookup abstract parameters. The client substitutes the selected choice's `value` (string or number) directly without any arithmetic evaluation. Use this form whenever an abstract parameter may resolve to a string.

Expression strings are pure arithmetic; see [Expression Language Reference](#expression-language-reference) below for the complete token, operator, function, and device constant inventory. The result is rounded to the nearest integer and clamped to the valid backend domain for the target parameter. Lookup parameter ids must not appear inside `expr` strings; use `{ "ref": "..." }` for those. Palette `source` is the one exception: it accepts only a literal string or a `{ "ref": "..." }` object because palette source selection is string-bearing rather than arithmetic.

Each stage declares a single `parameters` map: `paramId → value`.

Example expressions:

| Expression | Meaning |
|------------|---------|
| `"speed * -3800 + 42000"` | Inverts speed (1–10) into a tick-span rate using ad-hoc scale/offset |
| `"(6000 / breath_rate) / ms_per_tick"` | Converts a bpm-style rate into ticks using the device tick period |
| `"breath_depth * 655"` | Scales 0–100% depth into 0–65535 maximum level |
| `"breath_depth * -328 + 32768"` | Derives a receding floor from depth |
| `"clamp(speed * 6553, 0, 65535)"` | Scales speed (0–10) to a 0–65535 fraction, guarded against overflow |

### Stage Spec

A **Stage Spec** describes one entry in the Scene's ordered stage list:

| Field        | Description |
|--------------|-------------|
| `stageIndex` | Explicit ordinal; matches position in `stages[]` |
| `effectId`   | Backend effect or overlay id (e.g., `"colorloop"`, `"intensity_in_time"`) |
| `parameters` | Map of `paramId → value`, where each value is a JSON literal, expression object, or ref object |

Index 0 is always a source (fill or motion) stage; higher indices are later stages and, under the current Scene authoring rules, are expected to use filter or overlay-style effects. This is consistent with the segment scene-stage composition model (A4-segment-scene-stage-composition.md). The Scene spec does not impose a fixed maximum stage count.

### Expression Language Reference

The expression language used in `{ "expr": "..." }` values is a pure arithmetic evaluator: no side effects, no control flow, no string operations. All identifiers resolve to numeric values.

#### Tokens

| Token class     | Examples                  | Notes |
|-----------------|---------------------------|-------|
| Integer literal | `0`, `42`, `65535`        | Decimal notation; for a negative literal, apply the unary `-` operator |
| Float literal   | `1.5`, `0.25`             | Permitted as intermediate values; the final result is rounded to the nearest integer before assignment |
| Identifier      | `speed`, `ms_per_tick`    | Abstract parameter id (Slider / Toggle / Select only) or device constant id |
| Operator        | `+` `-` `*` `/`           | See operator table below |
| Grouping        | `(` `)`                   | Standard parenthesized sub-expression |
| Function call   | `min(a, b)`, `clamp(...)` | See built-in functions table below |

Lookup abstract parameter ids and string values are not valid expression tokens; use `{ "ref": "param_id" }` for Lookup parameters.

#### Operators

| Operator     | Arity        | Precedence  | Description |
|--------------|--------------|-------------|-------------|
| `-` (unary)  | Unary prefix | 4 (highest) | Arithmetic negation |
| `*`          | Binary infix | 3           | Multiplication |
| `/`          | Binary infix | 3           | Division (floating-point; result is rounded to nearest integer at assignment) |
| `+`          | Binary infix | 2           | Addition |
| `-` (binary) | Binary infix | 2           | Subtraction |

Operators at the same precedence level associate left-to-right. Parentheses override precedence in the standard way. No comparison, logical, bitwise, or conditional operators are defined. Discrete choices between named values belong in a Lookup abstract parameter, not in expression conditionals; Toggle parameters gate values via arithmetic (`toggle * targetValue`).

#### Built-in Functions

| Function | Signature            | Description |
|----------|----------------------|-------------|
| `min`    | `min(a, b)`          | Returns the smaller of the two values |
| `max`    | `max(a, b)`          | Returns the larger of the two values |
| `clamp`  | `clamp(v, lo, hi)`   | Constrains `v` to the inclusive range `[lo, hi]`; equivalent to `max(lo, min(v, hi))` |
| `abs`    | `abs(v)`             | Returns the absolute value of `v` |

All function arguments may be identifiers, numeric literals, operator expressions, or nested function calls.

#### Device Constants

| Identifier    | Description |
|---------------|-------------|
| `ms_per_tick` | Duration of one render tick in milliseconds, read from the control surface at resolution time. Use this to convert human-meaningful durations (e.g., milliseconds per cycle) into tick-span values rather than baking in raw tick counts derived from a specific device configuration. |

---

## JSON Schema (Informal)

```json
{
  "id": "temporal_rainbow_breath",
  "displayName": "Temporal Rainbow Breath Cycle",
  "description": "Full-spectrum hue rotation modulated by a smooth breathing intensity envelope.",
  "tags": ["ambient", "slow"],
  "version": 1,

  "palette": {
    "source": "lw.temporal-rainbow",
    "parameters": {
      "saturation": 255,
      "brightness": 255,
      "step_index": { "expr": "speed * 3" }
    }
  },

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
      "builtInType": "waveform",
      "defaultChoice": 0,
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

**Palette:**

- `source`: literal `"lw.temporal-rainbow"`
- `saturation`: literal `255`
- `brightness`: literal `255`
- `step_index`: expr `speed * 3` → `round(5 × 3) = 15`

**Stage 0 — colorloop:**

- `phase_rate`: expr `speed * -3800 + 42000` → `round(5 × −3800 + 42000) = 23000` ticks (moderate rotation speed)
- `scale_palette`: literal `false`

**Stage 1 — intensity_in_time:**

- `cycle_rate`: expr `breath_rate * -3000 + 35000` → `round(4 × −3000 + 35000) = 23000` ticks (moderate breath period)
- `maximum_level`: expr `breath_depth * 655` → `round(70 × 655) = 45850` (~70% peak brightness)
- `minimum_level`: expr `breath_depth * -328 + 32768` → `round(70 × −328 + 32768) = 9808` (~15% floor)
- `waveform`: ref `waveform` → choice 0 value `"sine"` (substituted directly)
- `background_mode`, `phase_offset_fraction`: literals `"hold_minimum"`, `0`

For this worked example, the render pipeline receives one palette assignment (`paletteSource = "lw.temporal-rainbow"`, `paletteParameters = [...]`) plus a two-stage `effectStages[]` assignment. It has no awareness that a Scene spec was involved.

---

## Resolution Flow

When a client applies a Scene spec to a segment:

1. **Obtain the spec** — fetch from device catalog or local client storage.
2. **Collect abstract parameter values** — from user input or fall back to `defaultValue` per descriptor.
3. **Resolve the palette block** — if `palette` is present:
  a. Resolve `source` from either a literal string or a `{ "ref": "param_id" }` Lookup binding.
  b. Resolve each entry in `palette.parameters` using the same literal / `expr` / `ref` rules described below for stage parameters.
4. **Resolve each stage** — for each stage spec:
   a. Start with an empty parameter map.
   b. For each entry in `parameters`:
      - JSON literal → copy as-is.
      - `{ "expr": "..." }` → evaluate the expression with the current Slider/Toggle/Select abstract parameter values substituted, round to the nearest integer, and clamp to the backend domain.
      - `{ "ref": "param_id" }` → look up the referenced Lookup parameter's currently selected choice and copy its `value` (string or number) as-is.
5. **Construct the resolved render intent** — produce optional `paletteSource`, optional `paletteParameters`, and ordered `effectStages[]` values using the resolved parameter maps and the `effectId` from each stage spec.
6. **Issue the segment render mutation command** — use the same CQRS command path used for any other segment palette or effect-stage change.

The render pipeline receives fully-resolved configured render intent. The Scene spec identity is not transmitted in the command.

---

## Storage and Catalog

Scene specs have no dedicated device-side catalog. If a spec needs to be persisted on the device, it is stored as a value in the A10 preset value store, using a key path such as `scenes/temporal_rainbow_breath`. The device stores the spec as an opaque string; it has no awareness of the Scene format.

Clients own all Scene spec data and resolution logic. The device only ever receives the resulting resolved `paletteSource`, `paletteParameters`, and `effectStages[]` values through the normal segment render mutation command(s).

---

## Authoring Notes

### Understanding the Domain Transform

The backend uses these integer domains for effect parameters (see `A4-effects-normalized-parameter-domains.md`):

- **Phase / intensity fractions:** `0..65535` (`uint16_t` normalized, 0 = 0%, 65535 = 100%)
- **Rate / tick span:** `uint32_t` — larger values mean slower animation; the exact range is per-effect. Because tick spans are device-specific, prefer expressions that divide a human-meaningful duration (in milliseconds) by `ms_per_tick` rather than baking in raw tick counts derived from a specific device configuration.
- **Enum selections:** integer index or named string, depending on the effect descriptor

A user-facing speed slider (1..10, higher = faster) targeting a tick-span rate (higher = slower) must produce a decreasing output in the expression. Example expression `"speed * -3800 + 42000"`:

| speed | backend tick rate |
|-------|-------------------|
| 1     | 38 200            |
| 5     | 23 000            |
| 10    | 4 200             |

### Multi-Target Expressions

One abstract parameter id may appear in multiple expression strings — targeting different stage parameters on the same stage, different stages, or both. A single "Depth" parameter driving both `maximum_level` and `minimum_level` on an intensity overlay is a typical multi-target pattern.

The same reuse is allowed across palette and stage settings. For example, one abstract `speed` parameter may simultaneously drive a palette `step_index` setting and an effect-stage `phase_rate` setting.

### Validation Responsibilities

Clients authoring or importing specs should validate:

- `stageIndex` values are unique and form a contiguous zero-based sequence.
- Scene specs do not have a fixed stage-count limit; any number of stages is valid as long as the stage indexes and stage-kind rules remain valid.
- If a `palette` block is present, `palette.source` resolves only from a literal string or a Lookup `{ "ref": "..." }`; arithmetic expressions are not valid for source selection.
- If a `palette` block is present, every abstract parameter id referenced in `palette.source` or `palette.parameters` exists in `abstractParameters`.
- If `palette.source` resolves to a registered palette id, `palette.parameters` should use parameter ids supported by that palette descriptor; if `palette.source` resolves to inline stops, `palette.parameters` should be omitted.
- Every abstract parameter id referenced in an `expr` or `ref` exists in `abstractParameters`.
- `expr` strings use only the operators, built-in functions, device constants, and identifier types defined in the Expression Language Reference. Lookup ids must not appear in `expr` strings; those require `{ "ref": "..." }` instead.
- Every Lookup parameter has exactly one of `choices` or `builtInType` — not both, not neither. `defaultChoice` must be a valid index into the effective choices list (inline or expanded from the built-in type).
- `ref` objects reference only Lookup parameter ids.
- Index 0 uses a source-stage effect id; higher indices use overlay effect ids.

---

## Relationship to Other Documents

| Document | Relationship |
|----------|-------------|
| `A4-segment-scene-stage-composition.md` | Defines the configured render-state target shape that Scene resolution produces: palette intent plus ordered `effectStages[]` |
| `A4-effects-normalized-parameter-domains.md` | Authoritative reference for concrete parameter ids and backend integer domains |
| `A4-rendering-domain-effects-and-palettes.md` | Rendering pipeline ownership model; unchanged by this spec |
| `A10-client-preset-value-store.md` | Primary storage path for Scene specs on the device; specs are stored as opaque preset values |
| `docs/vision-plan/06-rendering-and-effects.md` | Authoritative rendering pipeline; this spec requires no changes to it |
