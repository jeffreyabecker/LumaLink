# Fire Palette Heat-Field Simulation

Status: reference design

This document describes a fire generation strategy based on evolving a 1D heat field and mapping that scalar field through a fire palette.

Unlike the analytic envelope-driven HSB design, this approach is stateful. The visual structure emerges from repeated simulation steps rather than from directly evaluating closed-form envelopes.

## Goals

- Produce flame structure from a simple dynamic simulation.
- Separate fire behavior from color rendering.
- Support ember zones, rising heat, and random ignition events.
- Keep the state compact and integer-friendly.

## Non-Goals

- Does not require direct HSB authoring.
- Does not guarantee exact artistic shape at each palette index.
- Does not attempt full fluid simulation.

## 1. Core Idea

Maintain an array of heat values across the flame domain:

- `heat[i] in 0..255`

Each update cycle performs several steps:

1. Cool cells slightly.
2. Move heat upward and diffuse it.
3. Randomly inject new heat near the ignition zone.
4. Map heat values into colors.

This family is often more convincing for tall flame motion because upward transport is built into the model.

## 2. Domain Model

For a 1D strip or palette profile:

- `i = 0` is the ignition side
- increasing `i` moves toward the cooler flame tip

The heat array can be interpreted as:

- direct pixel intensities for a rendered strip
- a temporary field from which palette stops are sampled
- a scalar profile later mapped through any color curve

## 3. Update Pipeline

### 3.1 Cooling

Every cell loses some heat each frame.

`heat[i] = max(0, heat[i] - cool(i, t))`

The cooling term may be:

- constant
- random per cell
- biased by position

Position bias is useful because the ignition region usually should not go fully black as easily as the tip.

### 3.2 Upward Drift and Diffusion

Heat should move away from the ignition region and blur slightly.

One practical stencil is:

`heat[k] = (heat[k - 1] + 2 * heat[k - 2]) / 3`

This gives directional drift plus mild smoothing.

Other valid stencils include:

- `(2 * heat[k - 1] + heat[k - 2]) / 3`
- `(heat[k - 1] + heat[k - 2] + heat[k - 3]) / 3`

Different stencils change the sharpness and speed of the flame front.

### 3.3 Random Ignition

New heat is injected near the base.

```text
if random8() <= sparking:
    y = random8(ignitionZone)
    heat[y] = qadd8(heat[y], sparkAmount)
```

The spark amount can vary by position so lower cells ignite more aggressively than higher cells.

### 3.4 Color Mapping

Each heat value is mapped into a warm palette or heat-to-color curve.

`color[i] = sampleFirePalette(heat[i])`

This is a key architectural difference from the HSB-envelope model:

- heat-field simulation generates scalar structure first
- palette mapping is only the final rendering step

## 4. Relationship to Palette Generation

This approach is not inherently "a palette generator." It is better described as a fire profile generator.

However, it can still be adapted to palette systems in two ways.

### 4.1 Direct Stop Sampling

If the heat field length matches the desired stop count, each field element can become one palette stop.

### 4.2 Resampled Heat Curve

Maintain a larger heat field for dynamics and sample it down to evenly spaced palette stops.

This is preferable when the consuming palette format expects a small number of stops but the simulation benefits from more detail.

## 5. Rendering Strategies

### 5.1 Palette Lookup

Map heat directly through a fixed fire palette.

Pros:

- simple
- art-directable through palette authoring

Cons:

- hue behavior is indirect

### 5.2 Heat-to-HSB Curve

Map heat into HSB procedurally.

This hybrid approach combines the emergent field behavior of simulation with the coupled hue and saturation behavior of an HSB pipeline.

## 6. Control Parameters

The most important controls are:

- `cooling`
- `sparking`
- `ignitionZone`
- `sparkAmountMin`
- `sparkAmountMax`
- `diffusionStencil`
- `minimumBaseHeat`

These controls affect behavior directly and are easier to reason about than many palette-space knobs.

## 7. Strengths

- Produces emergent upward movement naturally.
- Good for strips where flame motion should feel transported rather than merely pulsed.
- Scales well from simple torch looks to more aggressive bonfire looks.
- Decouples thermal structure from color policy.

## 8. Weaknesses

- More stateful than envelope evaluation.
- Harder to make follow a very specific art-directed flame silhouette.
- Requires per-frame updates of the field.
- Can look repetitive if the random source or stencil is poor.

## 9. Variations

### 9.1 Protected Ignition Zone

Force a non-zero minimum heat near the base so the flame does not repeatedly collapse into black.

### 9.2 Variable Cooling Gradient

Apply stronger cooling toward the top of the field.

### 9.3 Multiple Spark Bands

Allow several ignition subzones for bushfire or furnace looks.

### 9.4 2D Extension

Use a 2D grid and add lateral blur or diffusion.

## 10. Reference Integer Update

```text
for each i:
    heat[i] = max(baseHeatFloor(i), heat[i] - random8(coolingRange))

for k from end to 2:
    heat[k] = (heat[k - 1] + 2 * heat[k - 2]) / 3

if random8() <= sparking:
    y = random8(ignitionZone)
    heat[y] = qadd8(heat[y], random8(sparkMin, sparkMax))

for each i:
    color[i] = sampleFirePalette(heat[i])
```

## 11. When To Choose This Approach

Choose heat-field simulation when:

- flame motion itself matters more than exact authored palette shape
- upward movement should emerge from the model
- a state array is acceptable
- you want the option to swap palettes without changing flame behavior

## 12. Summary

Heat-field simulation is the strongest alternative to direct HSB envelope generation when the goal is dynamic, stateful flame behavior. It treats color as the rendering layer and heat as the real animated signal.