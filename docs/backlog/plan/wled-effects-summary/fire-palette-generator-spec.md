# Fire Palette Generator Specification

Status: reference design

This document specifies a palette generator for a fire-like effect driven by HSB math and multiple envelopes.

This level of effect-specific detail is intentionally beyond the normal scope of LumaWave. The document exists as a reusable design reference for another codebase where a richer, more opinionated procedural palette system is appropriate.

Related alternative reference notes:

- [Fire Palette Flicker Modulation](fire-palette-flicker-modulation.md)
- [Fire Palette Smoothed Target Modulation](fire-palette-smoothed-target-modulation.md)
- [Fire Palette Heat-Field Simulation](fire-palette-heat-field-simulation.md)
- [Fire Palette Noise-Field Indexing](fire-palette-noise-field-indexing.md)

## Goals

- Generate a convincing fire palette from procedural math rather than fixed hand-authored stops.
- Keep the model centered on HSB so artistic controls map to hue, saturation, and brightness directly.
- Use multiple envelopes so the effect has a stable ember bed, a broader flame body, and narrower hot flares.
- Keep the core math integer-friendly so embedded and real-time implementations remain practical.
- Separate envelope math from fire-specific composition so the same primitives can be reused elsewhere.

## Non-Goals

- This is not a proposal for the default LumaWave palette surface.
- This does not define a noise system, particle system, or full 2D fluid simulation.
- This does not attempt physically accurate black-body radiation.
- This does not define a fixed visual preset library.

## 1. Conceptual Model

The generator produces a palette over a one-dimensional palette domain:

- palette index domain: `x in [0, 255]`
- animation time or phase: `t`

At each palette index, the generator computes a scalar heat signal and then maps that signal into HSB space.

The central design choice is that hue, saturation, and brightness are not treated as unrelated random channels. Fire reads correctly when all three are coupled through heat:

- low heat: dark red or red-orange
- medium heat: orange
- high heat: yellow
- peak heat: yellow-white, produced by reduced saturation at high brightness

In other words, the generator should not choose random RGB colors and hope they look like fire after interpolation. It should derive color from a structured heat field.

## 2. High-Level Signal Flow

The palette generator should evaluate the following pipeline for each output stop or sample point:

1. Evaluate several normalized envelopes across the palette domain.
2. Animate one or more of those envelopes over time.
3. Combine the envelopes into a single heat signal.
4. Convert heat into hue, saturation, and brightness using coupled transfer functions.
5. Convert HSB to RGB for the final palette output.

The top-level model is:

`heat(x, t) = clamp(ember(x) + body(x) + flare(x, t) - cooling(x), 0, 255)`

Then:

`hue(x, t) = hueFromHeat(heat(x, t))`

`sat(x, t) = satFromHeat(heat(x, t), flare(x, t))`

`bri(x, t) = briFromHeat(heat(x, t))`

Finally:

`rgb(x, t) = hsbToRgb(hue(x, t), sat(x, t), bri(x, t))`

## 3. Domain and Numeric Representation

The reference design assumes an 8-bit palette domain and 8-bit HSB channels:

- domain index: `0..255`
- envelope output: `0..255`
- hue: `0..255`
- saturation: `0..255`
- brightness: `0..255`

This is deliberate:

- It matches common palette sampling surfaces.
- It keeps math cheap on microcontrollers.
- It provides predictable behavior when blending or serializing palette state.

Intermediate sums should use at least 16-bit unsigned arithmetic. Intermediate products for blended expressions should use at least 32-bit arithmetic.

## 4. Envelope Primitives

The effect should be built from reusable envelope functions rather than hard-coded branches inside the fire generator.

Each envelope is evaluated over the domain `x in [0, 255]` and returns `0..255`.

### 4.1 Linear Ramp

Useful for gradual heating or cooling from one side of the palette to the other.

Increasing ramp:

`rampUp8(x) = x`

Decreasing ramp:

`rampDown8(x) = 255 - x`

General windowed ramp:

`windowRamp8(x, start, end)` returns:

- `0`, when `x <= start`
- `255`, when `x >= end`
- otherwise `((x - start) * 255) / (end - start)`

### 4.2 Triangle Envelope

Useful for centered or moving flame lobes.

For center `c` and half-width `w`:

- `0`, when `abs(x - c) >= w`
- otherwise `255 - (abs(x - c) * 255) / w`

Equivalent integer form:

```text
distance = abs(x - c)
if distance >= w: return 0
return 255 - ((distance * 255) / w)
```

### 4.3 Smooth Bell Envelope

Triangle envelopes are useful but visibly geometric if used directly. A smoother bell should be derived by passing a normalized triangle through a shaping curve.

Let:

`u = triangle8(x, c, w)`

Then a bell envelope can be approximated with an easing function such as `smoothstep`, cubic ease, or cosine-like easing.

Examples:

- `bellSmooth8(x, c, w) = smoothstep8(u)`
- `bellCubic8(x, c, w) = cubicEaseInOut8(u)`
- `bellCosine8(x, c, w) = cosineLike8(u)`

This is preferable to embedding fire-specific custom math in the generator because the same bell primitive can be reused for glows, sunrises, scan pulses, and other effects.

### 4.4 Attack-Decay Envelope

Useful for flare shapes that rise quickly and fall more slowly.

Define four control points:

- `start`
- `peakStart`
- `peakEnd`
- `end`

Then:

- `0`, when `x <= start`
- rising ramp from `start` to `peakStart`
- `255`, from `peakStart` to `peakEnd`
- falling ramp from `peakEnd` to `end`
- `0`, when `x >= end`

This lets a flare have a sharp ignition front and a broader cooling tail.

## 5. Fire Envelope Roles

The generator should compose several envelopes with distinct semantic roles.

### 5.1 Ember Bed

The ember bed is the low, steady base heat level that prevents the entire palette from collapsing into black between flares.

Properties:

- broad
- low amplitude
- slow or no motion
- strongest near the source side of the flame

Recommended construction:

`ember(x) = scale8(rampDown8(x), emberGain)`

Where `scale8(a, b)` is the standard 8-bit scale operation:

`scale8(a, b) = (a * b + 127) / 255`

### 5.2 Flame Body

The body is the dominant warm mass of the flame. It should be broader than the flare and visually stable enough that the effect does not read as random flicker.

Recommended construction:

`body(x) = scale8(bellSmooth8(x, bodyCenter, bodyWidth), bodyGain)`

The body may drift slightly over time, but its motion should be much slower than the flare motion.

### 5.3 Core Flare

The flare is the animated hot region that briefly pushes the flame toward yellow or white.

Recommended construction:

`flare(x, t) = scale8(bellCubic8(x, flareCenter(t), flareWidth), flareGain)`

The flare center is time-varying. A simple first implementation may use a repeating phase ramp or triangle wave.

Example:

`flareCenter(t) = flareBaseCenter + triangleWave8(t * flareStep)`

or, for a narrower motion range:

`flareCenter(t) = flareMin + scale8(triangleWave8(t * flareStep), flareTravel)`

### 5.4 Tip Cooling

The cooling term reduces heat toward the upper or trailing edge of the flame.

Recommended construction:

`cooling(x) = scale8(rampUp8(x), coolingGain)`

This pushes the far end darker and redder, helping the palette read as a flame gradient rather than a generic warm stripe.

## 6. Heat Composition

The reference composition is:

`heat = clamp(ember + body + flare - cooling, 0, 255)`

This should be evaluated in a wider intermediate type:

```text
heatWide = ember + body + flare
if cooling >= heatWide:
    heat = 0
else:
    heat = min(255, heatWide - cooling)
```

This formulation is intentionally simple. It yields predictable artistic controls:

- `emberGain` controls how much of the palette remains warm even in calm frames.
- `bodyGain` sets the main flame mass.
- `flareGain` controls how often the palette reaches hot yellow-white states.
- `coolingGain` controls how quickly the flame dies off across the domain.

## 7. Mapping Heat to HSB

This is the most important part of the design.

The generator should not map heat only to brightness. Fire becomes convincing when hue and saturation move with heat.

### 7.1 Hue Transfer

Hue should move from ember red toward hot yellow as heat increases.

Define:

- `emberHue`: low-heat hue, often near red-red-orange
- `hotHue`: high-heat hue, often near yellow

Then:

`hue = lerp8(emberHue, hotHue, hueProgress)`

Where:

`hueProgress = smoothstep8(heat)`

Using a shaped progress rather than raw heat keeps the lower part of the flame red-orange for longer and compresses the yellow transition into the hotter range.

Example nominal hue range in an 8-bit HSB wheel:

- ember hue: `0..8`
- body orange: `10..24`
- hot yellow: `28..43`

Exact values depend on the HSB conversion and the desired art direction.

### 7.2 Brightness Transfer

Brightness should mostly follow heat, but a slight curve often looks better than a direct identity mapping.

Simplest form:

`bri = heat`

Preferred form:

`bri = smoothstep8(heat)`

Alternative form for stronger dark-to-mid contrast:

`bri = cubicEaseInOut8(heat)`

Using a shaped brightness curve gives more visual separation between ember regions and active flame regions.

### 7.3 Saturation Transfer

Saturation should stay high for most of the flame and then drop only near the hottest peaks.

This is what creates a yellow-white core instead of a fully saturated yellow band.

Define:

- `baseSat`: nominal saturation for the warm flame body
- `whiteCoreGain`: how aggressively peak heat desaturates the hottest regions

First compute a whiteness signal:

`whiteCore = scale8(smoothstep8(flare), whiteCoreGain)`

Then:

`sat = baseSat - scale8(heat, satFalloffGain) - whiteCore`

or, in a simpler coupled form:

`sat = clamp(baseSat - whiteCore, 0, 255)`

The second form is usually the safer default. It prevents the whole flame from becoming washed out and reserves desaturation for flare-driven hotspots.

### 7.4 Recommended Combined Form

One practical combined mapping is:

```text
hueProgress = smoothstep8(heat)
hue = lerp8(emberHue, hotHue, hueProgress)

whiteCore = scale8(smoothstep8(flare), whiteCoreGain)

bri = heat
sat = clamp(baseSat - whiteCore, minSat, 255)
```

Where `minSat` is often non-zero, for example `32` to `96`, so the hottest points do not become totally neutral unless that is a deliberate artistic choice.

## 8. Time Evolution

The generator needs temporal behavior, but the motion should be simple and controlled.

Recommended moving parts:

- flare center moves over time
- flare gain may pulse slightly over time
- body center may drift slowly
- ember bed changes rarely or not at all

The simplest time source is a monotonically increasing step counter.

Example:

```text
phase = phase + step
flareCenter = flareMin + scale8(triangleWave8(phase), flareTravel)
```

For more natural variation, a second slow phase can modulate flare width or flare gain:

```text
flareWidthNow = flareWidthMin + scale8(triangleWave8(phaseSlow), flareWidthTravel)
flareGainNow = flareGainMin + scale8(triangleWave8(phaseVerySlow), flareGainTravel)
```

This keeps the effect deterministic while avoiding perfectly repeated frames over short windows.

## 9. Palette Stop Generation

If the output is a palette rather than a direct pixel shader, the generator should rebuild palette stops at evenly distributed domain indexes.

For `N` stops:

`stopIndex[i] = (i * 255) / (N - 1)`

Then evaluate the fire model at each stop index.

This produces a palette that can be sampled later with whatever wrap and blend behavior the target codebase prefers.

Important consequence:

The palette generator alone only controls color evolution over the palette domain. Convective motion across LEDs still comes from how the palette is sampled across pixels over time.

In other words:

- temporal palette updates animate the color field itself
- moving sample indexes animate that field through space

The strongest fire results typically use both.

## 10. Reference Integer Helpers

The following helpers are sufficient for a first implementation:

```text
scale8(a, b) = (a * b + 127) / 255

lerp8(left, right, progress):
    return left + ((right - left) * progress + 127) / 255

clamp8(v):
    if v < 0: return 0
    if v > 255: return 255
    return v
```

If the codebase already has `smoothstep8`, `cubicEaseInOut8`, or `cosineLike8`, those should be reused instead of duplicating near-identical effect-local easing logic.

## 11. Suggested Generator Parameters

The following parameter set gives enough control without turning the API into a full procedural graph editor.

Core shape:

- `stopCount`
- `emberHue`
- `hotHue`
- `baseSaturation`
- `minSaturation`

Envelope gains:

- `emberGain`
- `bodyGain`
- `flareGain`
- `coolingGain`
- `whiteCoreGain`

Envelope placement:

- `bodyCenter`
- `bodyWidth`
- `flareBaseCenter`
- `flareWidth`
- `flareTravel`

Animation:

- `phaseStep`
- `bodyDriftStep`
- `flarePulseStep`

The design should avoid preset catalogs in the generator itself. Presets, if a consuming codebase wants them, should live above the generator as optional authored configurations.

## 12. Recommended Defaults

These values are intentionally conservative and should yield a readable first-pass flame:

- `stopCount = 16`
- `emberHue = 2`
- `hotHue = 36`
- `baseSaturation = 255`
- `minSaturation = 64`
- `emberGain = 72`
- `bodyGain = 140`
- `flareGain = 120`
- `coolingGain = 96`
- `whiteCoreGain = 160`
- `bodyCenter = 88`
- `bodyWidth = 96`
- `flareBaseCenter = 64`
- `flareWidth = 40`
- `flareTravel = 72`
- `phaseStep = 5`
- `bodyDriftStep = 1`
- `flarePulseStep = 3`

These are not meant as shipped library presets. They are reference values for evaluating whether the math behaves plausibly.

## 13. Reference Pseudocode

```text
for each stop index x:
    ember = scale8(255 - x, emberGain)

    bodyShape = bellSmooth8(x, bodyCenterNow, bodyWidth)
    body = scale8(bodyShape, bodyGain)

    flareShape = bellCubic8(x, flareCenterNow, flareWidthNow)
    flare = scale8(flareShape, flareGainNow)

    cooling = scale8(x, coolingGain)

    heatWide = ember + body + flare
    if cooling >= heatWide:
        heat = 0
    else:
        heat = min(255, heatWide - cooling)

    hueProgress = smoothstep8(heat)
    hue = lerp8(emberHue, hotHue, hueProgress)

    whiteCore = scale8(smoothstep8(flare), whiteCoreGain)

    sat = clamp8(max(minSaturation, baseSaturation - whiteCore))
    bri = heat

    rgb = hsbToRgb(hue, sat, bri)
```

## 14. Visual Tuning Notes

- If the result looks like a sunset gradient rather than fire, increase flare influence and reduce body width.
- If the result looks too yellow, lower `hotHue` or reduce `whiteCoreGain`.
- If the result looks washed out everywhere, desaturation is happening too early; tie it more strongly to flare than to heat.
- If the result flickers chaotically, the ember bed and flame body are too weak relative to the moving flare.
- If the result looks flat, the brightness transfer is probably too linear or the cooling term is too small.

## 15. Extension Points

The same framework can be extended later with:

- multiple simultaneous flares
- deterministic pseudo-random flare reseeding
- asymmetric flare envelopes
- per-stop turbulence offsets
- temperature curves approximating black-body color more closely

Those are optional follow-ons. The design in this document should remain viable without them.

## 16. Summary

The key design decision is to model fire as a heat-driven HSB field composed from several envelopes.

The effect succeeds when:

- envelope roles are distinct
- hue moves from ember red toward hot yellow with increasing heat
- saturation drops only in the hottest flare-driven regions
- brightness follows the combined heat field
- palette motion and spatial sampling motion are treated as separate concerns

That produces a procedural fire palette generator that is compact, deterministic, integer-friendly, and visually more convincing than random warm-color interpolation.