# A4 - WLED Fire Motion Systems Reference

## Objective

Extract the motion systems used by WLED fire-family effects in `C:\ode\wled\wled00\fx.cpp` so LumaLink can reuse the useful animation ideas without copying WLED's runtime model, global segment state, or exact effect packaging.

This note is a behavior inventory and decomposition aid. It is not the source of truth for LumaLink architecture. LumaLink backlog and rendering docs remain authoritative.

## Scope

- `mode_fire_flicker()`
- `candle(bool multi)`, `mode_candle()`, and `mode_candle_multi()`
- `mode_fire_2012()`
- `mode_2Dfirenoise()`
- `mode_noisefire()`
- `mode_particlefire()`
- `mode_particleFire1D()`

## Summary

WLED does not use one shared fire motion model. Its fire-looking effects are built from several distinct motion systems:

1. stateless random brightness subtraction
2. target-chasing brightness envelopes
3. 1D heat-cell simulation with cooling, diffusion, and stochastic ignition
4. noise-field advection through a fire-colored palette
5. particle-source flame sprays with wind and turbulence

Those systems differ more in how motion is generated than in how color is rendered. In several cases, the final fire appearance is mostly palette mapping layered on top of a separate motion engine.

For LumaLink, that means "fire" should not be treated as one monolithic implementation category. The reusable seams are motion families plus color families, with only a narrow hotspot contract when chroma needs pre-brightness coupling.

## Motion-System Taxonomy

## 1. Stateless Random Dimming

Representative WLED effect:

- `mode_fire_flicker()`

Core idea:

- every update computes a fresh random dim amount per pixel
- the dim amount is subtracted from a solid base color or from a palette-derived color
- no per-pixel history is preserved beyond the current frame

Motion model:

- temporally discontinuous
- noise-driven
- no explicit drift, advection, or inertia
- apparent movement comes from uncorrelated flicker variation across pixels and frames

Important implementation traits in WLED:

- update cadence is quantized by `cycleTime = 40 + (255 - speed)`
- `intensity` scales the brightness loss range
- each pixel samples `random8(lum)` and immediately applies that attenuation
- palette mode keeps hue/chroma stable and varies brightness through the palette brightness argument

What this is good at:

- cheap flame shimmer
- torch-like or gas-fire sparkle where continuity is less important
- brightness animation layered over an already-fire-colored source

What this is not:

- not a flame transport simulation
- not a coherent upward motion model
- not a hotspot propagation model

LumaLink interpretation:

- treat this as a brightness overlay pattern, not as a fire source
- this belongs with flicker/attenuation overlays, not with chroma generation

## 2. Target-Chasing Brightness Envelope Motion

Representative WLED effects:

- `candle(false)` via `mode_candle()`
- `candle(true)` via `mode_candle_multi()`

Core idea:

- each flame instance stores a current brightness, a target brightness, and a fade step
- every frame, brightness moves toward the target by a fixed step
- when the target is reached, a new random target is chosen and a new step size is derived from the distance to that target

Motion model:

- piecewise linear brightness pursuit
- stochastic target selection with deterministic easing between targets
- visually smooth because randomness happens at target changes, not every frame

Important implementation traits in WLED:

- `intensity` determines the allowed target range and therefore flicker depth
- `speed` selects a coarse fade divisor and therefore controls responsiveness, not oscillator period
- single-candle mode uses one shared envelope for the whole segment
- multi-candle mode runs one independent envelope per pixel
- rendered color is a blend between a fixed color and a palette-derived color, driven by the current envelope value

What this is good at:

- candle flames
- steady warm flicker with believable persistence
- effects where motion should feel organic without obvious upward translation

What this is not:

- not a transport simulation
- not a heat-column model
- not an explicit turbulence or advection system

LumaLink interpretation:

- treat this as a reusable temporal brightness engine
- concurrency should be a parameter of the engine, not a separate effect architecture
- this is still overlay-domain or intensity-domain behavior unless paired with a dedicated flame source

## 3. Cellular Heat Advection And Diffusion

Representative WLED effect:

- `mode_fire_2012()`

Core idea:

- maintain a 1D array of heat values
- cool each cell
- advect and diffuse heat upward
- randomly inject new sparks near the ignition zone
- map the resulting heat field to palette colors

Motion model:

- upward scalar transport
- discrete diffusion
- stochastic base ignition
- coherent motion emerges from repeated field evolution, not from direct pixel animation

Important implementation traits in WLED:

- ignition zone is the lowest 10 percent of the segment or at least 3 pixels
- cooling is applied per cell every frame, with stronger cooling when the main simulation tick advances
- upward drift uses a weighted average of lower neighbors
- sparks are injected probabilistically near the base using `intensity`
- `speed` acts as cooling pressure in this implementation
- final rendering is palette lookup from heat, capped below full-white range
- 2D segments optionally blur the result to create lateral side-burn

What this is good at:

- classic flame columns
- rising embers and white-hot base behavior
- effects where the motion identity is inseparable from a heat field

What this is not:

- not a general-purpose brightness overlay
- not just flicker depth modulation
- not a palette animation with arbitrary post-effects

LumaLink interpretation:

- this is the strongest example of a source-side fire model
- the important reusable seam is the heat or hotspot scalar field, not the exact WLED data layout
- this is where pre-RGB hotspot coupling makes sense

## 4. Noise-Field Advection Through Fire Color

Representative WLED effects:

- `mode_2Dfirenoise()`
- `mode_noisefire()`

Core idea:

- sample a Perlin-noise field that changes over time
- use position-dependent scaling to convert noise into brightness or palette index
- render the field with a warm or fire-biased palette

Motion model:

- continuous field advection through noise space
- no explicit particles or cells
- no target chasing
- spatial coherence comes from the continuity of the noise function

### 4a. `mode_2Dfirenoise()`

System characteristics:

- 2D matrix-only
- one axis is scaled from `intensity`, the other from `speed`
- time advances the noise input directly via `strip.now / 4`
- vertical position multiplies the sampled noise so lower and upper regions land in different palette zones
- brightness is also spatially shaped across the matrix

Practical effect:

- looks like a continuously boiling flame sheet
- motion is more like flowing texture than separate tongues of flame

### 4b. `mode_noisefire()`

System characteristics:

- 1D strip
- samples noise with spatial position on one axis and time on the other
- scales the noise result by distance along the strip so one end drops toward black
- audio volume controls final brightness, but the motion itself comes from the advected noise field

Practical effect:

- reads as an animated fire texture with a loudness-controlled energy level

What this family is good at:

- ambient flame walls
- procedural fire backdrops
- continuously moving heat texture without explicit ignition events

What this is not:

- not hotspot transport in the Fire 2012 sense
- not a convincing ember-spark emission model by itself

LumaLink interpretation:

- this is best understood as chroma-domain or texture-domain source motion
- it can feed a fire palette well, but it does not by itself solve white-core hotspot behavior

## 5. Particle Flame Spray Systems

Representative WLED effects:

- `mode_particlefire()`
- `mode_particleFire1D()`

Core idea:

- fire is modeled as emitted particles with lifetime, velocity, and source behavior
- source emitters are periodically respawned or retuned
- particles move upward, age, blur, and are palette-colored by the particle system renderer

Motion model:

- Lagrangian particle transport rather than Eulerian field simulation
- explicit source emitters
- velocity, variance, lifetime, and force application drive the result

### 5a. `mode_particlefire()`

System characteristics:

- 2D particle system
- multiple flame sources are distributed around a configurable spread region
- each source has lateral and upward velocity plus randomized lifetime and variance
- optional wind comes from a slowly moving Perlin-noise field
- optional turbulence applies curl-like lateral perturbation to particles in the bottom quarter of the frame
- extra sparks are emitted from the first flame source at a higher speed
- render path can motion-blur or smear-blur the particles

Practical effect:

- this is the richest motion system in the WLED fire family
- it supports width, wind, spread, and turbulence as first-class motion controls
- the fire feels like many emitted tongues and sparks rather than a scalar heat field

### 5b. `mode_particleFire1D()`

System characteristics:

- 1D particle system
- three base flames plus additional sources
- base flames have longer-lived, steadier emissions
- additional sources emit with different lifetime and speed scaling
- older or hotter particles are given extra forward motion
- cooling accelerates lifetime decay
- motion blur and color-by-age are enabled at the particle-system level

Practical effect:

- resembles a stylized flame train or jet on a strip
- keeps the visual idea of emitted fire while collapsing space to 1D

What this family is good at:

- explicit flame tongues
- sparks and bursts
- wind-reactive fire
- cases where motion structure matters more than strict heat realism

What this is not:

- not cheap
- not as compact or deterministic as a heat-cell model
- not naturally equivalent to a simple overlay stack

LumaLink interpretation:

- this is a separate source family from Fire 2012-style scalar heat
- if LumaLink wants fire with controllable wind and turbulence, particles are the cleanest reference seam

## Comparative Table

| WLED effect | Primary motion system | State shape | Spatial coherence source | Best LumaLink interpretation |
|---|---|---|---|---|
| `Fire Flicker` | stateless random dimming | none beyond current frame | none; independent random attenuation | brightness overlay |
| `Candle` | target-chasing envelope | current, target, fade step | one shared envelope | intensity overlay or warm flicker family |
| `Candle Multi` | target-chasing envelope | per-instance current, target, fade step | many independent envelopes | density-based intensity overlay family |
| `Fire 2012` | heat-cell simulation | 1D heat field | upward advection plus diffusion | fire source with hotspot seam |
| `2D Firenoise` | advected noise field | implicit in time-varying noise input | Perlin continuity | fire-texture source |
| `Noisefire` | advected noise field | implicit in noise sampling | Perlin continuity | fire-texture source with energy modulation |
| `PS Fire` | 2D particle flame sprays | particle set plus sources | shared sources, forces, and blur | advanced fire source |
| `PS Fire 1D` | 1D particle spray | particle set plus sources | source emissions and blur | stylized 1D fire source |

## Design Implications For LumaLink

## 1. Separate motion family from color family

WLED frequently gets a fire look by combining a motion system with a fire-colored palette. LumaLink should preserve that separation where possible:

- motion system decides how energy moves
- chroma system decides how heat or brightness is colored
- only hotspot-sensitive desaturation needs a narrow cross-over seam

## 2. Not all fire-looking effects should become one module type internally

LumaLink should expect at least these internal families:

- brightness overlays for random dimming and candle-like envelopes
- scalar fire sources for heat-field motion
- texture fire sources for noise-driven motion
- particle fire sources for emitter-driven flame motion

## 3. Upward motion is not universal across WLED fire effects

Only some WLED fire effects use explicit vertical transport:

- `Fire 2012` does
- `PS Fire` does
- `PS Fire 1D` does in 1D form

Others are mostly temporal brightness or noise evolution:

- `Fire Flicker`
- `Candle`
- `Candle Multi`
- `2D Firenoise`
- `Noisefire`

That matters because LumaLink should not force every fire effect through one "rising heat" abstraction.

## 4. Brightness overlays should stay simple

The WLED effects that are easiest to reinterpret as overlays are:

- `Fire Flicker`
- `Candle`
- `Candle Multi`

The other fire families are source-side motion systems and should not be squeezed into overlays just because they modulate brightness.

## 5. The strongest reusable fire-specific seam is hotspot or energy state

Across these families, the most reusable fire-specific bridge into chroma is not "brightness" alone but a stronger notion of heat or hotspot intensity. That is what allows:

- white-core behavior
- yellow-white collapse at peaks
- bright spark emphasis without globally washing out the palette

That matches LumaLink's current direction of encoding or preserving a narrow hotspot contract between fire source and fire-aware overlays.

## Recommended LumaLink Mapping

- `Fire Flicker` -> brightness overlay preset or simple fire-specific overlay
- `Candle` and `Candle Multi` -> warm flicker family overlays
- `Fire 2012` -> scalar heat-based fire chroma source
- `2D Firenoise` and `Noisefire` -> noise-texture fire chroma sources
- `PS Fire` and `PS Fire 1D` -> future particle-fire source family

## Practical Extraction For Current Fire Work

For the current `FireHeatFieldPalette` plus fire-overlay split, the WLED study suggests:

- keep `Fire 2012` as the main mental model for source-side hotspot propagation
- use `Fire Flicker` and candle-family behavior as references for overlay-side brightness motion, not for chroma generation
- treat noise-fire and particle-fire as future source-side expansion paths when the current scalar hotspot seam is no longer enough

## Related References

- `C:\ode\wled\wled00\fx.cpp`
- `docs/backlog/plan/architecture/A4-warm-flicker-family-reference.md`
- `docs/backlog/task-lists/001-fire-chroma-and-brightness-overlay-backlog.md`
