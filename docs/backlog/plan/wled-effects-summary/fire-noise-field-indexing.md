# Fire Palette Noise-Field Indexing

Status: reference design

This document describes a fire-like generation strategy that uses a moving noise field to drive palette indexes and brightness.

Unlike heat-field simulation, this approach does not explicitly model cooling, diffusion, or sparks. Instead, it relies on a structured scalar field, usually Perlin-like or value noise, to produce turbulent motion.

## Goals

- Produce more turbulent and less overtly synthetic fire motion.
- Keep color policy separate from scalar field generation.
- Reuse palette lookup machinery already present in the target system.
- Support 1D or 2D implementations.

## Non-Goals

- Does not encode flame physics directly.
- Does not inherently preserve an ignition region.
- Does not guarantee upward transport unless explicitly biased.

## 1. Core Idea

Evaluate a moving scalar noise field:

`n(x, t) in 0..255`

Then use that field to index a warm palette or to derive both palette index and brightness.

The generic form is:

`index(x, t) = indexMap(n(x, t), x)`

`bri(x, t) = brightnessMap(n(x, t), x)`

`color(x, t) = samplePalette(index(x, t), bri(x, t))`

The noise field provides motion and texture. The palette provides the fire coloration.

## 2. Why It Works

Noise fields naturally produce:

- coherent local variation
- smooth temporal change when animated continuously
- structure at multiple scales

This makes them useful for flames, smoke, lava, aurora, and other organic effects.

## 3. 1D Form

For a 1D strip or palette domain:

`n(x, t) = noise8(x * scaleX + offset(t))`

Then:

`index = n(x, t)`

or a biased version:

`index = scale8(n(x, t), domainBias(x))`

The biased form is useful because plain noise often lacks an obvious ignition side.

## 4. 2D Form

For a matrix:

`n(x, y, t) = noise8(x * scaleX, y * scaleY + offset(t))`

Then apply a vertical bias so lower rows can become hotter than upper rows.

Example:

`index = min(255, scale8(n(x, y, t), verticalHeat(y)) + emberBias(y))`

This turns a generic noise field into a flame-like one.

## 5. Palette Index Mapping

Three useful mappings are common.

### 5.1 Direct Indexing

`index = noise`

This is simplest but often too unconstrained for flame behavior.

### 5.2 Position-Biased Indexing

`index = scale8(noise, positionGain(x))`

This makes one side of the domain hotter on average.

### 5.3 Combined Position and Noise

`index = min(255, scale8(noise, gain) + baseHeat(x))`

This is generally the strongest default because it preserves a warm base while still adding turbulence.

## 6. Brightness Mapping

Noise can also drive brightness directly.

Examples:

- `bri = noise`
- `bri = smoothstep8(noise)`
- `bri = scale8(noise, verticalBias(x))`

Separating index and brightness mapping allows a warm palette lookup with an independently shaped intensity field.

## 7. Time Evolution

Animate the noise field by translating the sampling coordinates over time.

Examples:

- scroll upward along one axis
- drift diagonally
- use different rates for different axes

For 1D flames, a simple moving offset is often enough:

`offset(t + 1) = offset(t) + speed`

For richer motion, use two offsets or mix octaves.

## 8. Multi-Scale Noise

A stronger variant sums two or more noise layers:

`n = scale8(noiseA, weightA) + scale8(noiseB, weightB)`

Then clamp to `0..255`.

Large-scale noise gives body motion. Small-scale noise gives flicker and texture.

## 9. Art Direction Controls

Useful controls include:

- `scaleX`
- `scaleY`
- `scrollSpeed`
- `baseHeatBias`
- `brightnessGain`
- `octaveMix`

These controls are intuitive once the noise field is understood, but less directly flame-specific than heat or HSB controls.

## 10. Strengths

- Organic, turbulent appearance.
- No explicit heat state array required.
- Easy to extend to 2D.
- Works well with palette-driven rendering systems.

## 11. Weaknesses

- Generic noise alone does not imply fire.
- Needs positional bias or a warm palette to read correctly.
- Harder to express precise flame anatomy such as ignition and flare events.
- May look cloudy or lava-like if the palette or biasing is not chosen carefully.

## 12. Relationship to Fire Palette Generation

This approach is best understood as "scalar field first, palette second."

As with heat-field simulation, the palette is primarily a rendering curve.

The difference is that the scalar field is not physically inspired. It is procedurally textured.

## 13. Reference Pseudocode

```text
for each sample x:
    noiseValue = noise8(x * scaleX + offset)
    index = min(255, scale8(noiseValue, turbulenceGain) + baseHeatBias(x))
    brightness = scale8(noiseValue, brightnessGain)
    color = samplePalette(index, brightness)
```

## 14. When To Choose This Approach

Choose noise-field indexing when:

- you want a turbulent or stylized flame
- you already have good noise primitives
- you want to reuse a palette-based rendering pipeline
- 2D support matters and you do not want to simulate heat transport directly

## 15. Summary

Noise-field indexing is a strong alternative when the target look is organic and turbulent rather than explicitly heat-simulated. It works best when combined with a warm palette and a positional bias that enforces a believable hot-to-cool gradient.