# A4 - Warm Flicker Family Reference

## Objective

Capture the relevant WLED `fx.cpp` findings for warm fire and candle-style effects so PicoLED can clone the useful behavioral seams without copying WLED's runtime model, metadata format, or segment-global state layout.

This note is a behavior reference, not a source-of-truth design override. The backlog and A4 rendering architecture remain authoritative for PicoLED decomposition.

For the broader fire-family motion taxonomy across WLED fire, noise-fire, and particle-fire variants, see `A4-wled-fire-motion-systems-reference.md`.

## Scope

- WLED `Candle` and `Candle Multi` shared engine behavior.
- WLED `Fire Flicker` relationship to the candle path.
- WLED `Fire 2012` relationship to the candle path.
- Practical implications for PicoLED's `flicker_family` design.

## Summary

The WLED warm-flicker family splits into three distinct implementations:

1. `candle(bool multi)` is the shared flicker engine for `Candle` and `Candle Multi`.
2. `mode_fire_flicker()` is a separate stateless random dimmer and does not use the candle engine.
3. `mode_fire_2012()` is a separate heat-map simulation and does not use the candle engine.

For PicoLED backlog purposes, the verified shared-core family is therefore still correctly described as:

- `flicker_family` -> `Candle`, `Candle Multi`

`Fire Flicker` may still be representable as a registration or preset near that family later, but it is not evidence that WLED itself uses one shared implementation across all warm fire effects.

## WLED Shared Candle Engine

WLED implements the candle-family core as `uint16_t candle(bool multi)`.

The `multi` flag changes only the number of independently evolving flicker envelopes:

- `false`: one shared envelope drives the entire segment.
- `true`: one independent envelope per pixel drives the segment.

The visible candle behavior comes from short fades between randomly chosen brightness targets rather than from fully random per-frame brightness noise.

## Runtime State Model In WLED

Each flicker instance stores three state values:

- current brightness `s`
- target brightness `s_target`
- per-frame fade increment `fadeStep`

Single-candle mode stores one triplet in segment environment fields:

- `SEGENV.aux0` -> `s`
- `SEGENV.aux1` -> `s_target`
- `SEGENV.step` -> `fadeStep`

Multi-candle mode allocates three bytes per independent flicker instance in `SEGENV.data` and evolves each instance separately.

That state model is the key seam PicoLED should preserve conceptually while moving it into per-instance effect-owned runtime storage.

## Behavioral Controls In WLED

### 1. Intensity controls flicker depth

WLED maps `SEGMENT.intensity` into the range of possible target brightness values.

High intensity:

- increases the spread of possible target levels,
- lowers the effective floor,
- produces deeper and more dramatic brightness dips.

Low intensity:

- narrows the target range,
- keeps the envelope closer to peak brightness,
- produces a steadier glow.

This maps cleanly to PicoLED's planned `flicker_depth` vocabulary.

### 2. Speed controls response sharpness

WLED does not model speed as a direct oscillator period. Instead it buckets speed into a small set of fade-step divisors.

Higher speed:

- reduces the divisor,
- increases `fadeStep`,
- causes the envelope to chase each new target more aggressively.

Lower speed:

- increases the divisor,
- reduces `fadeStep`,
- makes transitions softer and slower.

For PicoLED this should become an explicit temporal control such as `cycle_time_ms` or another deterministic response-time parameter rather than preserving WLED's speed-bucket heuristic.

### 3. Multi-candle changes concurrency, not the envelope algorithm

`Candle` and `Candle Multi` do not differ in the underlying brightness-evolution rule.

They differ only in how many independent flicker envelopes run at once:

- `Candle`: one envelope over the whole segment.
- `Candle Multi`: one envelope per pixel in the current WLED implementation.

This supports PicoLED's existing direction to treat the family as one shared core and expose concurrency through a parameter such as `density` or a future exact-count control rather than as a separate engine.

## Rendering Model In WLED

The candle engine is brightness-driven, not hard-coded fire-color driven.

For each flicker instance WLED renders by blending:

- a fixed segment color `SEGCOLOR(1)`
- a palette-derived color from `SEGMENT.color_from_palette(...)`

using the current envelope value `s` as the blend amount.

The important architectural point is that the engine itself evolves only brightness state. The final warm look comes from the chosen color sources and blend strategy.

For PicoLED, this reinforces the backlog rule that warm or ember-biased presentations should stay palette-selectable and should prefer palette generators, palette-role anchors, or registration defaults over effect-local hard-coded ember ramps.

## Separate WLED Paths

### `Fire Flicker`

`mode_fire_flicker()` is a simpler effect than the candle engine:

- no persistent target state,
- no fade-toward-target envelope,
- no per-instance runtime model beyond the current frame,
- each update picks a fresh random dim amount and subtracts it from either a solid base color or a palette sample.

That means it reads more like a stateless random dimmer than a candle flame envelope.

### `Fire 2012`

`mode_fire_2012()` is a heat-cell simulation with a completely different model:

- cooling,
- upward diffusion,
- stochastic ignition near the base,
- heat-to-color palette mapping.

This belongs with heat-map and atmosphere families, not with the candle-style flicker core.

## PicoLED Design Implications

### 1. Keep one flicker-family engine

PicoLED should continue to model candle-style warm flicker as one reusable engine with per-instance runtime state for:

- current level,
- target level,
- response rate or step size,
- deterministic RNG state where needed.

### 2. Treat concurrency as a family parameter or registration preset

WLED's `multi` flag supports PicoLED's current design direction:

- one family engine,
- different registrations or presets for whole-segment versus many-independent flickers,
- no need for separate implementation classes just because concurrency changes.

### 3. Prefer explicit temporal semantics over WLED speed buckets

PicoLED should not copy WLED's bucketed `speedFactor` behavior directly.

Instead:

- expose deterministic time-domain controls such as `cycle_time_ms`,
- derive envelope chase speed from those controls,
- keep frame-rate independence explicit.

### 4. Keep palette participation explicit

Warm-flicker presets should not silently collapse into fixed ember math.

Preferred PicoLED approach:

- palette-derived foreground and background roles,
- warm or ember-biased palette generators where needed,
- registration defaults that bias the family toward candle or fire looks without removing palette choice.

### 5. Keep `Fire Flicker` and `Fire 2012` separate in architecture work

If PicoLED later exposes WLED-inspired variants near the same user-facing area, the architecture should still keep the engines distinct:

- `flicker_family` for candle-style target-chasing brightness envelopes,
- a separate stateless dimmer-style path if a `fire_flicker` registration is wanted,
- a separate heat/simulation path for `Fire 2012`-style effects.

## Recommended PicoLED Family Shape

For the Phase F backlog, the current family guidance remains sound:

- core: `flicker_family`
- canonical parameters: `cycle_time_ms`, `flicker_depth`, `density`, `background_mode`

Recommended interpretation of those parameters based on the WLED study:

- `cycle_time_ms`: target-chase cadence and overall flicker responsiveness
- `flicker_depth`: amplitude of brightness-target variation
- `density`: number or approximate density of independent flicker envelopes across the segment
- `background_mode`: palette-derived non-flame layer behavior

Any candle, candle-multi, or fire-biased presentations should then come from registrations, locked defaults, or palette generators rather than from splitting the core implementation.

## Related References

- `A4-wled-fire-motion-systems-reference.md`
- `../../task-lists/001-fire-chroma-and-brightness-overlay-backlog.md`