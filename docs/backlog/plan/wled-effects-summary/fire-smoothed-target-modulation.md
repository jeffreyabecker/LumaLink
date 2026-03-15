# Fire Scalar Drivers And Smoothing

Status: reference design

This document consolidates two earlier fire-oriented ideas into one architecture:

- noise-field indexing as a scalar source strategy
- smoothed target modulation as a temporal shaping strategy

The key simplification is that these are not competing designs. One answers where the fire control signal comes from, and the other answers how fast it is allowed to move.

## Goals

- Define one fire-oriented scalar pipeline instead of multiple overlapping plans.
- Keep color policy separate from scalar generation.
- Separate source generation from temporal shaping.
- Support lightweight deterministic implementations on embedded targets.
- Support both per-pixel and higher-level palette-parameter modulation.

## Non-Goals

- Does not prescribe a full fluid or heat simulation.
- Does not require noise for every fire effect.
- Does not require palette regeneration every frame.
- Does not force a 2D-only or 1D-only implementation.

## 1. Core Model

Represent the effect as a scalar driver pipeline:

`raw(x, t) = source(x, t, sourceParams)`

`shaped(x, t) = temporalShape(raw, previousState, shapingParams)`

`index(x, t) = indexMap(shaped, x, renderParams)`

`bri(x, t) = brightnessMap(shaped, x, renderParams)`

`color(x, t) = samplePalette(index, bri)`

This decomposition is the important consolidation. It gives one vocabulary for both prior plans.

## 2. Source Strategies

The source strategy defines the raw fire signal before temporal shaping.

### 2.1 Noise-Field Source

Use a moving scalar noise field:

`raw(x, t) = noise8(x * scaleX + offset(t))`

or in 2D:

`raw(x, y, t) = noise8(x * scaleX, y * scaleY + offset(t))`

This is the right choice when the target look needs:

- coherent spatial turbulence
- organic body motion
- multi-scale texture
- a natural extension to 2D flames

Noise is best treated as a field source, not as a smoothing method.

### 2.2 Smoothed-Target Source

Maintain a scalar state `s`, a target `sTarget`, and a move rate `fadeStep`.

`raw(t + 1) = moveToward(raw(t), sTarget, fadeStep)`

When the target is reached, sample a new target and rate.

This is the right choice when the target look needs:

- candle wander
- lantern shimmer
- torch breathing
- simple deterministic modulation without a noise field

This source is primarily temporal, not spatial. It works best for one global driver or a small set of flame cells.

### 2.3 Hybrid Source

A useful default is to combine a spatial source with a slower shared modulation signal.

Example:

`raw(x, t) = scale8(noiseField(x, t), globalWander(t))`

This keeps turbulence while adding slower flame character changes.

## 3. Temporal Shaping Strategies

Temporal shaping is the real consolidation point. It can be applied to either source family.

### 3.1 None

Use the raw source directly.

This is valid for already-smooth sources or intentionally nervous flame motion.

### 3.2 Move-Toward Smoothing

Use bounded rise and fall steps:

```text
if target > current:
    current = min(target, current + riseStep)
else:
    current = max(target, current - fallStep)
```

This is integer-friendly and gives art-directable asymmetry.

### 3.3 Low-Pass Or EMA-Style Smoothing

Apply a simple low-pass filter:

`shaped = shaped + alpha * (raw - shaped)`

In integer implementations this becomes a weighted blend or right-shift form.

This is useful when a noise field is visually correct but too jittery.

### 3.4 Separate Rise And Fall Response

Fire often looks better when heating and cooling have different rates.

Examples:

- faster rise, slower fall for flare persistence
- slower rise, faster fall for ember collapse

This is the most valuable general smoothing extension and likely covers much of what earlier separate plans were trying to express.

## 4. Mapping The Shaped Scalar

Once a shaped scalar exists, several output interpretations become available.

### 4.1 Palette Index

`index = shaped`

or a biased version:

`index = min(255, scale8(shaped, gain) + baseHeatBias(x))`

### 4.2 Brightness

`bri = shaped`

or:

`bri = scale8(shaped, brightnessGain)`

### 4.3 Higher-Level Palette Parameter Modulation

Use the shaped scalar to modulate palette or generator parameters instead of direct per-pixel output.

Examples:

- flare gain
- ember floor
- white-core intensity
- palette scroll speed
- turbulence gain

This is often the cleanest interpretation for a palette-centric renderer.

## 5. Position And Bias

Neither source family automatically reads as fire without some spatial or semantic bias.

Useful bias terms include:

- ignition-side heat bias
- vertical heat falloff
- ember floor
- flare ceiling

Example:

`index = min(255, scale8(shaped, turbulenceGain) + baseHeatBias(x))`

This is why smoothing alone cannot replace noise-field indexing. Smoothing changes response, while bias defines flame anatomy.

## 6. Parameter Set

If these ideas are implemented as one effect family, the shared parameter surface should stay small.

Recommended core groups:

### 6.1 Source Parameters

- `sourceMode`: `noise-field`, `smoothed-target`, or `hybrid`
- `scaleX`
- `scaleY`
- `scrollSpeed`
- `targetFloor`
- `targetCeiling`
- `targetBias`

### 6.2 Smoothing Parameters

- `smoothingMode`: `none`, `move-toward`, `low-pass`
- `riseRate`
- `fallRate`
- `targetRetargetRate`
- `globalWanderMix`

### 6.3 Rendering Parameters

- `baseHeatBias`
- `brightnessGain`
- `turbulenceGain`
- `paletteScrollSpeed`
- `flareGainMax`

This is the most practical consolidation: do not keep separate top-level effect plans when a common source plus shaping parameter model is enough.

## 7. When To Use Each Mode

Use `smoothed-target` when:

- the flame is small
- spatial coherence matters less than temporal softness
- you want candle or lantern behavior

Use `noise-field` when:

- the flame needs turbulent structure
- the output spans a strip or matrix with visible anatomy
- 2D support matters

Use `hybrid` when:

- you want spatial turbulence and slower shared wander
- the pure noise result looks too mechanical
- the pure smoothed-target result looks too flat

## 8. Integer Math Guidance

All three modes should remain integer-friendly.

Useful helpers:

- `qadd8`
- `qsub8`
- `absDiff8`
- `scale8`
- fixed-point or shift-based smoothing

For move-toward shaping:

```text
if target > current:
    current = min(target, current + riseStep)
else:
    current = max(target, current - fallStep)
```

For low-pass shaping, prefer a shift-based form when possible.

## 9. Reference Pseudocode

```text
for each sample x:
    raw = source(x, t, sourceParams)

    if smoothingMode == moveToward:
        shaped = moveToward(previous[x], raw, riseRate, fallRate)
    else if smoothingMode == lowPass:
        shaped = lowPass(previous[x], raw, smoothingAmount)
    else:
        shaped = raw

    index = min(255, scale8(shaped, turbulenceGain) + baseHeatBias(x))
    brightness = scale8(shaped, brightnessGain)
    color = samplePalette(index, brightness)
    previous[x] = shaped
```

For a palette-parameter-driven version:

```text
globalDriver = source(t, sourceParams)
globalDriver = temporalShape(globalDriver, previousGlobal, shapingParams)
flareGainNow = scale8(maxFlareGain, globalDriver)
paletteScrollNow = scale8(maxScrollSpeed, globalDriver)
```

## 10. Summary

The two earlier ideas consolidate cleanly if they are treated as different parts of one pipeline.

- noise-field indexing is a source strategy
- smoothed-target modulation is a shaping or low-state source strategy
- smoothing parameters are valuable, but they do not replace spatial field generation

The practical design direction is one fire scalar architecture with interchangeable source modes and a shared set of smoothing parameters.