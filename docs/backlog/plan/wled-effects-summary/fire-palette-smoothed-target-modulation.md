# Fire Palette Smoothed Target Modulation

Status: reference design

This document describes a fire-like modulation strategy driven by smoothed random targets. Instead of simulating heat transport, the system chooses new brightness or blend targets and eases toward them over time.

This approach is especially useful for candle flames, lantern shimmer, and other small flame sources where soft temporal instability matters more than explicit upward convection.

## Goals

- Produce organic flicker without high-frequency noise.
- Avoid abrupt changes by easing toward randomly chosen targets.
- Keep the implementation deterministic and lightweight.
- Support both a global flame and multi-flame variants.

## Non-Goals

- Does not simulate diffusion or buoyant heat flow.
- Does not create thermal structure by itself.
- Does not require palette regeneration each frame.

## 1. Core Idea

Maintain a scalar control value `s` and a target value `sTarget`.

Each update:

1. Move `s` toward `sTarget` by some step.
2. When `s` reaches `sTarget`, choose a new target.
3. Use `s` to control brightness, blend amount, or envelope gain.

The model is:

`s(t + 1) = moveToward(s(t), sTarget, fadeStep)`

When `s == sTarget`, re-sample a new target and a new fade step.

This gives a low-pass random signal that reads as flame movement rather than harsh flicker.

## 2. Why It Works

Real small flames do not jump to entirely unrelated states every frame. They wander.

Smoothed target modulation captures that wandering by:

- keeping temporal continuity
- allowing irregular peak and trough durations
- making the output feel alive without requiring complex state simulation

## 3. Control Signal Variants

### 3.1 Brightness Blend Signal

Use `s` as a blend amount between a base color and a sampled palette color:

`output = blend(baseColor, paletteColor, s)`

This is good when the palette represents hotter states and the base color represents embers or background.

### 3.2 Envelope Gain Signal

Use `s` as a multiplier on one or more procedural envelopes:

`flareGainNow = scale8(flareGainMax, s)`

This is a strong match for a fire palette generator because it can modulate hotspot strength without changing the rest of the palette architecture.

### 3.3 Brightness Signal

Use `s` directly as a brightness scale:

`output = scaleColor(color, s)`

This is the simplest version and works well for candle-like effects.

## 4. Target Selection

Targets should not be uniformly random if a specific flame character is desired.

Useful target selection strategies:

- uniform random over a bounded range
- biased random favoring mid-high values
- two-stage random where very low values are rejected or lifted upward

A flame often looks better if low values are less common than mid values.

Example:

```text
target = random8(range) + random8(range)
if target < floor:
    target = floor + random8(range)
```

This yields a distribution biased toward the middle and upper range.

## 5. Fade Step Selection

Fade speed determines how quickly the flame changes character.

Recommended pattern:

1. Compute `difference = abs(sTarget - s)`.
2. Set `fadeStep` proportional to `difference`.
3. Clamp to at least `1`.

Example:

`fadeStep = max(1, difference >> speedFactor)`

This makes large jumps take more than one frame while still converging faster than tiny changes.

## 6. Single-Flame and Multi-Flame Forms

### 6.1 Single-Flame

One scalar state drives the whole strip or palette.

This is useful for:

- candles
- torches seen from a distance
- background ambience

### 6.2 Multi-Flame

Each flame or segment keeps its own state:

- `s[i]`
- `sTarget[i]`
- `fadeStep[i]`

This creates multiple independently breathing flame cells.

For a palette generator, multi-flame control can modulate separate envelope lobes or stop groups.

## 7. Palette-Centric Interpretation

In a palette-oriented system, the best use of this technique is often not "modulate every output sample independently." A better interpretation is:

- use smoothed random signals to drive palette parameters over time
- keep the palette itself spatially coherent

Examples:

- modulate flare gain
- modulate white-core desaturation amount
- modulate ember bed brightness
- modulate palette scroll speed

This keeps the flame coherent while still producing organic variation.

## 8. Integer Math

The technique is naturally integer-friendly.

Reference helpers:

`qadd8(a, b)` for saturating add

`qsub8(a, b)` for saturating subtract

`absDiff8(a, b)` for absolute difference

Move-toward step:

```text
if sTarget > s:
    s = min(sTarget, s + fadeStep)
else:
    s = max(sTarget, s - fadeStep)
```

## 9. Tuning Notes

- Faster target replacement gives nervous flame motion.
- Slower target replacement gives candle or lantern motion.
- A biased target distribution usually looks better than a flat one.
- If many independent states are used, some shared modulation helps avoid a disconnected look.

## 10. Best Use Cases

- Candle flames.
- Torch shimmer.
- A secondary modulation layer above a fire palette generator.
- Embedded systems where heat simulation is too state-heavy.

## 11. Limitations

This approach does not naturally produce:

- upward transport
- spark ignition events
- structured thermal fronts
- turbulence fields

It is about believable wandering intensity, not flame physics.

## 12. Reference Pseudocode

```text
if s == sTarget:
    sTarget = chooseTarget()
    diff = abs(sTarget - s)
    fadeStep = max(1, diff >> speedFactor)

if sTarget > s:
    s = min(sTarget, s + fadeStep)
else:
    s = max(sTarget, s - fadeStep)

flareGainNow = scale8(maxFlareGain, s)
```

## 13. Summary

Smoothed target modulation is a strong middle ground between static flicker and full heat simulation. It is simple, deterministic, and especially effective when used to drive higher-level fire parameters rather than raw per-pixel randomness.