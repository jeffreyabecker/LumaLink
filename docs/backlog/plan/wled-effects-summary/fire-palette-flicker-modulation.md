# Fire Palette Flicker Modulation

Status: reference design

This document describes the simplest fire-adjacent palette strategy: keep a warm source palette fixed and apply temporal brightness loss to each sample.

This is not a full fire simulation and it does not generate a new palette shape from heat. Instead, it assumes the source palette already reads as flame-like and adds believable instability by modulating brightness.

## Goals

- Preserve an existing authored warm palette.
- Add flame-like instability with very low implementation cost.
- Keep state requirements minimal or optional.
- Provide a useful building block for larger fire systems.

## Non-Goals

- Does not model convection or upward drift.
- Does not derive hue from heat.
- Does not create new hot cores or ember regions by itself.
- Does not produce a convincing fire effect if the source palette is not already flame-like.

## 1. Core Idea

For each palette sample or output pixel:

1. Sample a source palette normally.
2. Compute a flicker attenuation value.
3. Reduce brightness by that amount.

The abstract form is:

`output(x, t) = dim(sourcePalette(x, t), flicker(x, t))`

Where `flicker(x, t)` is a scalar in `0..255`.

The key property is that hue relationships stay intact because the palette is never structurally changed. Only intensity changes.

## 2. Why It Works

Human observers often accept brightness instability as "fire" if:

- the base palette is warm
- dimming is irregular rather than perfectly periodic
- neighboring samples do not all dim identically

This makes the approach useful as:

- a cheap standalone effect
- a post-process layer above a better fire palette
- a fallback mode for constrained targets

## 3. Source Palette Requirements

Because the algorithm does not create heat color relationships, the source palette matters a lot.

The palette should usually contain some progression through:

- black or very dark red
- red-orange
- orange
- yellow
- optional pale yellow or white

If the palette is too flat in brightness or too broad in hue, random dimming will look like a pulsing gradient rather than fire.

## 4. Scalar Flicker Models

### 4.1 Independent Random Flicker

The simplest version assigns each sample a random attenuation every frame.

`flicker(x, t) = random8(maxDrop)`

Then:

`outputBrightness = 255 - flicker`

Pros:

- trivial to implement
- no persistent state required

Cons:

- can look noisy or harsh
- does not feel physically connected across space or time

### 4.2 Shared Global Flicker With Local Jitter

A stronger variant uses a shared global fluctuation plus per-sample variation.

`flicker(x, t) = globalFlicker(t) + localJitter(x, t)`

With clamping to `0..255`.

This produces the impression of one flame body with local turbulence rather than unrelated sparkling.

### 4.3 Spatially Smoothed Flicker

Instead of fully independent random values, flicker can be generated on a coarse grid and interpolated.

Example:

1. Generate random flicker values every `k` palette units.
2. Interpolate between adjacent control points.

This preserves low cost while reducing harsh per-pixel discontinuities.

## 5. Brightness Mapping

The simplest mapping scales RGB directly:

`rgbOut = scaleColor(rgbIn, 255 - flicker)`

If the codebase has HSB or HSV access available, the same operation can be written as a value or brightness reduction:

`briOut = scale8(briIn, 255 - flicker)`

Brightness-only modulation is preferable to arbitrary RGB subtraction because it preserves hue better.

## 6. Recommended Math

Use standard 8-bit helpers:

`scale8(a, b) = (a * b + 127) / 255`

Then:

`dim8 = 255 - flicker`

`rOut = scale8(rIn, dim8)`

`gOut = scale8(gIn, dim8)`

`bOut = scale8(bIn, dim8)`

If white or other extra channels exist, scale them too.

## 7. Temporal Shaping

The random sequence should not be refreshed at an arbitrarily high rate.

Useful patterns:

- choose a new attenuation every `20..80 ms`
- keep the rate proportional to a user speed control
- optionally hold the previous attenuation and blend toward the new one for smoother flicker

Without temporal shaping, the result often reads as noise rather than flame.

## 8. Stronger Variant: Palette Index Stable, Brightness Unstable

One robust pattern is:

- keep palette index fully deterministic or spatially meaningful
- perturb only brightness over time

That avoids color popping while still animating the output.

For example:

`index = baseIndex(x, t)`

`color = samplePalette(index)`

`briScale = 255 - flicker(x, t)`

`output = scaleColor(color, briScale)`

This is often the best form of the approach.

## 9. Tuning Notes

- Too much attenuation range makes the flame disappear into black.
- Too little attenuation range looks like a static warm palette.
- Independent full-rate per-pixel randomness often looks electrical rather than organic.
- This approach improves noticeably when paired with a palette that already ramps in brightness.

## 10. Best Use Cases

- Candle-like gentle shimmer.
- A cheap modulation layer on top of a stronger fire palette.
- Small microcontrollers where stateful heat simulation is too expensive.
- Situations where authored palette identity should be preserved.

## 11. Limitations

This model does not produce:

- upward thermal transport
- flare ignition events
- meaningful hue shifts linked to heat
- emergent fire structure

If those are required, use a heat-field or noise-field approach instead.

## 12. Reference Pseudocode

```text
for each sample x:
    color = samplePalette(baseIndex(x, t))
    flicker = random8(maxDrop)
    dim = 255 - flicker
    output = scaleColor(color, dim)
```

## 13. Summary

Flicker modulation is the cheapest fire-adjacent strategy. It does not generate fire structure, but it can convincingly destabilize an already warm palette and works well as a supporting layer in more advanced systems.