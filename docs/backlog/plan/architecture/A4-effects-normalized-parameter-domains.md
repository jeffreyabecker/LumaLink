# A4 - Effects Normalized Parameter Domains

This note records the runtime storage domain for the current `effects.core` effect and overlay settings.

Public effect descriptors still expose normalized controls such as `phase_offset_fraction`, `density`, `flicker_depth`, `background_level`, `phase_skew`, `minimum_level`, `maximum_level`, and `edge_softness` as float sliders in the control/catalog surface. At parameter-application time, the runtime converts those normalized values into a closed 16-bit unit domain.

Canonical normalized runtime domain:

- `0..65535` as `uint16_t`
- `0` means 0%
- `65535` means 100%
- `32768` is the rounded midpoint for 50%

This domain is used for runtime blend, threshold, phase, and envelope math so the render path can stay deterministic and integer-native.

## Current Registrations

### Fill

- `scroll_rate`: `uint32_t` relative tick span
- `wrap_mode`: enum
- `blend_mode`: enum
- `scale_palette`: bool
- `palette_step`: `uint32_t`

### ColorLoop

- `scroll_rate`: `uint32_t` relative tick span
- `phase_offset_fraction`: `uint16_t` in `0..65535`
  Interpretation: normalized starting offset through palette space.
  Runtime use: converted to an 8-bit palette index phase by taking the high byte.
- `scale_palette`: bool
- `palette_step`: `uint32_t`

### Intensity In Time Overlay

- `cycle_rate`: `uint32_t` relative tick span
- `phase_offset_fraction`: `uint16_t` in `0..65535`
  Interpretation: normalized cycle offset.
- `phase_skew`: `uint16_t` in `0..65535`
  Interpretation: normalized duty-window skew.
- `minimum_level`: `uint16_t` in `0..65535`
  Interpretation: normalized lower intensity bound.
- `maximum_level`: `uint16_t` in `0..65535`
  Interpretation: normalized upper intensity bound.
- `waveform`: enum
- `background_mode`: enum
- `palette_step`: `uint32_t`

### Intensity In Space Overlay

- `drift_rate`: `uint32_t` relative tick span
- `phase_offset_fraction`: `uint16_t` in `0..65535`
  Interpretation: normalized spatial phase offset.
- `phase_skew`: `uint16_t` in `0..65535`
  Interpretation: normalized waveform skew.
- `minimum_level`: `uint16_t` in `0..65535`
  Interpretation: normalized lower intensity bound.
- `maximum_level`: `uint16_t` in `0..65535`
  Interpretation: normalized upper intensity bound.
- `waveform`: enum
- `background_mode`: enum
- `palette_step`: `uint32_t`

### Wipe And Sweep

- `travel_rate`: `uint32_t` relative tick span
- `edge_softness`: `uint16_t` in `0..65535`
  Interpretation: normalized transition-band width across the segment.
  Runtime use: seam softness is evaluated in the same `0..65535` domain as pixel position and seam position.
- `background_mode`: enum
- `travel_mode`: enum
- `scale_palette`: bool
- `palette_step`: `uint32_t`

Associated runtime-only values for `WipeTravelEffect` also use the same closed 16-bit unit domain:

- seam position: `0..65535`
- pixel position: `0..65535`
- seam blend amount: `0..65535`

### Sparkle Overlay

- `churn_rate`: `uint32_t` relative tick span
- `density`: `uint16_t` in `0..65535`
  Interpretation: normalized occupancy threshold for deterministic sparkle activation.
- `background_mode`: enum
- `background_level`: `uint16_t` in `0..65535`
  Interpretation: normalized background brightness multiplier.
- `palette_step`: `uint32_t`

### Complement Overlay

- `blend_amount`: `uint16_t` in `0..65535`
  Interpretation: normalized blend toward the per-channel complement of the current foreground color.
- `rgb_only`: bool
  Interpretation: when true, complement mapping is applied to the RGB channels only (hue-preserving).

### Flicker Overlay

- `cycle_rate`: `uint32_t` relative tick span
- `flicker_depth`: `uint16_t` in `0..65535`
  Interpretation: normalized maximum blend toward the background field.
- `density`: `uint16_t` in `0..65535`
  Interpretation: normalized envelope-density control across the segment.
- `background_mode`: enum
- `palette_step`: `uint32_t`

## Notes

- The runtime uses a closed unit interval, not a `0..65534` half-open domain.
- For palette-phase sampling, normalized `uint16_t` offsets are intentionally reduced to an 8-bit palette phase index by shifting right 8 bits.
- Public control descriptors may remain float sliders where that is the most usable external representation, but runtime settings should prefer integer-domain storage whenever the effect logic is fundamentally normalized-unit math.