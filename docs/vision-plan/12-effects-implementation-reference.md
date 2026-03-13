# WLED Effects & Implementation Reference

## Overview

Registry-based effect system — each mode is registered via `addEffect(id, &handler, metadata_string)` in `WS2812FX::setupEffectData()`.

**Metadata string format:** `"Name@speed_label,intensity_label;color1,color2,color3;palette;flags"`

**Key files:**
- [`wled00/FX.cpp`](wled00/FX.cpp) — effect implementations and `setupEffectData()` registration (line 12115+)
- [`wled00/FX_fcn.cpp`](wled00/FX_fcn.cpp) — segment/palette utilities, `Segment::loadPalette()`
- [`wled00/FX.h`](wled00/FX.h) — class definitions, `color_from_palette()` inline
- [`wled00/palettes.h`](wled00/palettes.h) — static gradient palette table

## WLED-to-PicoLED Mapping Notes

These notes are intended to guide PicoLED implementation planning, not to preserve WLED's flat mode catalog one-to-one.

### Important Naming Correction

- `mode_rainbow()` is registered as **`Colorloop`**, not `Rainbow`.
- `mode_rainbow_cycle()` is the effect registered as **`Rainbow`**.

For PicoLED, these should remain separate registrations:

- `colorloop`: whole-segment hue rotation
- `rainbow`: spatial rainbow moving across the segment

### Shared-Core Families Observed in WLED

Many WLED modes are thin wrappers over a smaller set of core implementations.

- **Blink/strobe family**: `Blink`, `Blink Rainbow`, `Strobe`, `Strobe Rainbow` all dispatch to the same `blink(...)` helper with different color sources and strobe timing flags.
- **Wipe/sweep family**: `Wipe`, `Sweep`, `Wipe Random`, `Sweep Random` all dispatch to `color_wipe(rev, useRandomColors)`.
- **Scan family**: `Scan` and `Scan Dual` share the same `scan(bool dual)` implementation.
- **Theater/running family**: `Theater` and `Theater Rainbow` share the `running(...)` helper; `Running`, `Running Dual`, and `Saw` share `running_base(saw, dual)`.
- **Scanner family**: `Scanner` and `Scanner Dual` share `larson_scanner(bool dual)`.
- **Sinelon family**: `Sinelon`, `Sinelon Dual`, and `Sinelon Rainbow` share `sinelon_base(dual, rainbow)`.
- **Meteor family**: `Meteor` and `Meteor Smooth` share `mode_meteor_core(bool smooth)`.
- **Fireworks family**: `Fireworks` and `Fireworks audio` share `mode_fireworks_core(bool useaudio)`; `Rain` mutates the buffer motion path and then reuses `mode_fireworks()`.
- **Popcorn family**: `Popcorn` and `Popcorn audio` share `mode_popcorn_core(bool useaudio)`.
- **Starburst family**: `Fireworks Starburst` and `Fw Starburst audio` share `mode_starburst_core(bool useaudio)`.
- **Twinklefox family**: `Twinklefox` and `Twinklecat` share `twinklefox_base(...)`.
- **Noise family**: `Noise 1` through `Noise 4` are all palette-sampled Perlin/noise variants that mainly differ in coordinate motion and brightness/index mapping.
- **Sparkle/background family**: `Sparkle`, `Sparkle Dark`, and `Sparkle+` all use the same palette-backed background idea plus a random highlight layer.

### Palette-Default and Preset Observations

Several WLED modes are differentiated as much by baked metadata defaults as by their core algorithm. In WLED this usually appears as `pal=...` in the metadata string.

- `Palette` is very close to PicoLED's current palette-fill default effect concept: sample the active palette across the segment and optionally animate the offset.
- PicoLED `DefaultEffect` should be treated as the zero-motion baseline of a broader fill compositor, not as a separate visual family from WLED `Palette`.
- PicoLED should not expose separate `palette`, `solid`, or `gradient` registrations for that family. If the catalog needs a selectable fill effect at all, it should be one fill-style registration whose visible result comes from palette choice plus motion and transition parameters such as `phase_rate`, `travel_rate`, and `edge_softness`.
- `Glitter` is explicitly layered over a palette-filled background in the implementation; it is better modeled in PicoLED as an overlay or a preset over palette fill rather than as a completely separate base algorithm.
- `Solid Glitter` is the same overlay idea over a solid background.
- `Fire Flicker`, `Candle`, and `Candle Multi` look more like presets over a warm flicker family than three fundamentally different engines.
- `Fireworks`, `Rain`, `Fireworks Starburst`, and `Fireworks 1D` are related enough that PicoLED should likely expose one or two simulation cores plus named presets rather than a fully separate implementation for each WLED label.
- `Static Pattern` and `Solid Pattern Tri` fit a generic pattern-fill family better than they fit standalone effect identities.
- WLED `Gradient` is not a distinct PicoLED family requirement; it is one parameterized presentation of the same generalized fill compositor.
- `Pacifica`, `Aurora`, `Colorwaves`, and `Fire 2012` still appear to be real effect identities; the default palette matters, but the algorithm is not reducible to palette choice alone.

### PicoLED Next-Pass Classification

Scope note: this next-pass classification is intentionally limited to the **1D non-audio** WLED catalog. Audio-reactive, 2D, GIF/image, and particle-system-heavy effects should remain deferred.

#### Unique Algorithms PicoLED Should Implement Directly

These should be treated as real effect identities or core engines in PicoLED rather than mere WLED compatibility wrappers.

- `Breathe`
- `Fade`
- `Random Colors`
- `Dynamic`
- `Colorloop` (`mode_rainbow`)
- `Rainbow` (`mode_rainbow_cycle`)
- `Twinkle`
- `Dissolve`
- `Traffic Light`
- `Aurora`
- `Fairy`
- `Fairytwinkle`
- `ICU`
- `Pride 2015`
- `Juggle`
- `Fire 2012`
- `Colorwaves`
- `Bpm`
- `Lake`
- `Railway`
- `Halloween Eyes`
- `Bouncing Balls`
- `Plasma`
- `Percent`
- `Heartbeat`
- `Pacifica`
- `Sunrise`
- `Phased`
- `Phased Noise`
- `Flow`
- `Dancing Shadows`
- `Washing Machine`
- `Blends`
- `TV Simulator`

#### Variants That Should Primarily Be Parameterized Families Or Presets

These should generally collapse into one registration per family, with parameter choices or presets covering WLED's named variants unless a materially different user mental model justifies a second id.

- **Blink/strobe core**:
  one parameterized `Blink` family; `Blink Rainbow`, `Strobe`, `Strobe Rainbow`, and `Strobe Mega` are presets or parameter ranges, not first-wave registrations
- **Wipe/sweep core**:
  one parameterized `Wipe` family; `Sweep`, `Wipe Random`, and `Sweep Random` are parameter choices or presets rather than separate first-wave registrations
- **Scan core**:
  one parameterized `Scan` family; dual behavior is a mirror-mode choice rather than a second id
- **Theater/running core**:
  one registration per motion concept, not per preset name: parameterized `Theater` and parameterized `Running`, with rainbow and saw-style variants expressed through parameters or presets
- **Chase core family**:
  one parameterized `Chase` family; random, rainbow, and multi-band variants are parameter choices or presets rather than separate ids
- **Scanner core family**:
  one parameterized `Scanner` family; dual behavior is a mirror-mode choice rather than a second id
- **Sinelon core family**:
  one parameterized `Sinelon` family; dual and rainbow variants are parameter choices or presets rather than separate ids
- **Meteor core family**:
  one parameterized `Meteor` family; smoothing is a parameter or preset rather than a second id
- **Twinklefox core family**:
  one parameterized `Twinklefox` family; sharper envelopes and reverse fades are parameter choices or presets rather than separate ids
- **Noise core family**:
  one parameterized `Noise` family; field motion and palette-index mapping select the former WLED variants
- **Pattern-fill core family**:
  one parameterized `Pattern Fill` family; color-layout differences are parameter choices or presets rather than separate ids
- **Spot core family**:
  one parameterized `Spots` family; animated-threshold behavior is a parameter or preset rather than a second id
- **Spark/fireworks simulation families**:
  one or two parameterized burst/ballistic families; `Rain`, `Fireworks Starburst`, and `Fireworks 1D` should be presets or adjacent parameterized modes rather than separate ids where the math is shared

#### Names That Should Become Presets or Overlays Instead of Standalone Effects

These are good candidates for a PicoLED preset/overlay model rather than direct one-class-per-name cloning.

- `Palette`, `Solid`, and `Gradient`:
  collapse into the fallback/default fill path or one optional `fill` registration rather than separate effect ids
- `Glitter`:
  palette-fill background plus glitter overlay
- `Solid Glitter`:
  solid-fill background plus glitter overlay
- `Sparkle`, `Sparkle Dark`, `Sparkle+`:
  sparkle overlays or sparkle presets over either solid-fill or palette-fill backgrounds
- `Fire Flicker`, `Candle`, `Candle Multi`:
  warm-flicker presets over one shared flicker engine
- `Static Pattern`, `Solid Pattern Tri`:
  pattern-fill presets over a generic pattern effect
- `Rain`:
  best modeled as a preset/variant over the fireworks or falling-spark simulation family, not as a separate top-level engine

### PicoLED Design Implication

The WLED catalog is broader than the number of distinct rendering engines it actually contains. PicoLED should therefore favor this decomposition:

1. **Core algorithms**: a small number of real effect engines
2. **Registrations**: human-facing entries with ids, labels, typed params, and clear palette participation semantics
3. **Presets**: named combinations of effect id, parameter defaults, and recommended palette
4. **Overlays**: additive sparkle/glitter-style layers that can sit on top of a base effect

Fill-family implication:

- PicoLED should not carry both a `solid_fill` engine and a `DefaultEffect` engine if both mean static palette sampling with no motion.
- `DefaultEffect` should remain the runtime's fallback/default implementation and also act as the zero-motion baseline for a generalized fill compositor.
- A user-facing solid look should come from choosing a solid palette over that baseline rather than from a duplicate effect implementation.
- WLED `Palette` is the same fill family with user-visible offset motion; zero offset motion collapses back to the `DefaultEffect` semantics.
- WLED `Gradient` should also collapse into that same fill family as a parameterized moving transition mode rather than remain a separate top-level effect identity.

Palette-participation review implication:

- PicoLED should keep palette selection globally available rather than carrying a per-registration palette-selection flag.
- The clearest early candidates for better palette participation are `Colorloop`, `Rainbow`, `Random Colors`, `Dynamic`, warm-locked flicker presets such as `Candle` and `Fire Flicker`, `Sunrise`, and `TV Simulator`.
- For those candidates, prefer palette remappers, palette generators, or clearer palette-role sampling rather than disabling palette interaction or internalizing all color logic inside the effect.

This is a better fit for PicoLED than cloning WLED's flat list mechanically, and it aligns with the project goal of replacing WLED's fixed metadata-string model with richer typed effect descriptors.

### PicoLED Consolidation Rules

These rules summarize how the WLED inventory should be translated into PicoLED effect registrations and parameter descriptors.

- Treat WLED names as user-facing registrations, not as proof that each name needs its own PicoLED engine class.
- Prefer one reusable implementation per motion or simulation pattern, with multiple registrations supplying fixed flags, fixed color-source modes, and different default values.
- Promote only user-meaningful controls into PicoLED parameter descriptors. If a WLED variant differs only by a hard-coded flag, palette default, or color source choice, model that as a preset registration rather than as a new public parameter.
- Use one stable parameter id per behavior across the catalog. The same rendering concept should keep the same id and display name across families.
- Name parameters after rendered behavior, not after WLED slider labels such as `speed`, `intensity`, `# of dots`, or `Fade rate`.

### Canonical Parameter Vocabulary

| Parameter id | Display name | Meaning |
|---|---|---|
| `cycle_rate` | Cycle Rate | Repetition speed for pulsing or gating effects that do not move a feature across space. |
| `travel_rate` | Travel Rate | Positional movement speed for wipes, scans, chases, scanners, and meteors. |
| `phase_rate` | Phase Rate | Palette, hue, or waveform phase advance over time. |
| `lit_fraction` | Lit Fraction | Fraction of each cycle spent visibly active in gate or strobe families. |
| `band_width` | Band Width | Width of a lit band, moving head, or active region. |
| `gap_width` | Gap Width | Spacing between repeated lit bands or theater windows. |
| `edge_softness` | Edge Softness | Softness of the transition boundary between two fills. |
| `trail_decay` | Trail Decay | How quickly prior pixels fade behind a moving element. |
| `spawn_rate` | Spawn Rate | Average rate at which random events are born. |
| `density` | Density | Approximate number of concurrent active elements. |
| `fill_level` | Fill Level | Fraction or percentage of the segment considered active. |
| `segment_count` | Segment Count | Number of repeated logical groups or zones. |
| `segment_width` | Segment Width | Width of each repeated logical group or pattern slice. |
| `blend_amount` | Blend Amount | Strength of blending between the palette-driven foreground and another layer. |
| `background_level` | Background Level | Contribution of the background layer when the foreground is sparse. |
| `twinkle_rate` | Twinkle Rate | Temporal speed for independent twinkle envelopes. |
| `flicker_depth` | Flicker Depth | Amplitude of random brightness variation in warm-flicker families. |
| `wave_count` | Wave Count | Number of simultaneous ripple or wavefront instances allowed. |
| `field_scale` | Field Scale | Spatial scale of a procedural field such as noise or broad palette waves. |
| `smoothing` | Smoothing | Toggle or enum controlling stepped versus interpolated motion or decay. |
| `waveform` | Waveform | Enum describing the envelope or oscillator shape, such as sine, triangle, saw, pulse, or eased breathe. |
| `mirror_mode` | Mirror Mode | Enum describing single-ended, mirrored, dual-opposed, or bounce-reflected motion. |
| `color_mode` | Color Mode | Enum describing procedural or event-driven color generation. Palette-derived foreground roles should be documented separately from `color_mode`. |
| `background_mode` | Background Mode | Enum describing how the background layer is filled. |
| `wrap_mode` | Wrap Mode | Enum describing how palette-space sampling behaves when an effect samples beyond palette bounds. |
| `blend_mode` | Blend Mode | Enum describing how palette stops are interpolated when an effect samples between them. |
| `foreground_anchor` | Foreground Anchor | Palette-space anchor position for families that need one stable accent sample from the selected palette. |
| `background_anchor` | Background Anchor | Palette-space anchor position for families that need a second stable palette-derived role distinct from the foreground. |

Palette-only color model:

- PicoLED render state carries an active `paletteId` per segment, not WLED-style global `color1`/`color2` slots.
- A solid look comes from choosing a single-color palette, not from a separate primary-color state channel.
- If an effect needs more than one visible color role at once, those roles must come from distinct sampling strategies over the same active palette, hidden registration presets that lock different palette anchors, or effect-local procedural generation.
- Do not design shared effect parameters around nonexistent global primary or secondary colors.

### Recommended Enum Option Sets

These option ids should be reused across effect registrations so the web UI and control contracts do not learn a different vocabulary per effect family.

#### `background_mode`

| Option id | Display name | Meaning |
|---|---|---|
| `off` | Off | No persistent background layer; inactive pixels are black. |
| `palette_fill` | Palette Fill | Background samples the active palette across the segment using the family's normal palette-space mapping. |
| `palette_accent` | Palette Accent | Background uses one anchored accent sample from the active palette rather than a full-segment palette field. |

#### `wrap_mode`

| Option id | Display name | Meaning |
|---|---|---|
| `clamp` | Clamp | Clamp palette-space sampling to the palette edges. |
| `circular` | Circular | Wrap palette-space sampling around the palette continuously. |
| `mirror` | Mirror | Reflect palette-space sampling back through the palette range. |
| `hold_first` | Hold First | Hold the first palette sample outside the lower bound. |
| `hold_last` | Hold Last | Hold the last palette sample outside the upper bound. |
| `blackout` | Blackout | Return black when sampling outside the palette range. |

#### `blend_mode`

| Option id | Display name | Meaning |
|---|---|---|
| `linear` | Linear | Linearly interpolate between adjacent palette stops. |
| `nearest` | Nearest | Use the nearest palette stop without interpolation. |
| `step` | Step | Switch abruptly between palette stops at their boundaries. |
| `hold_midpoint` | Hold Midpoint | Hold each stop until the midpoint before changing to the next. |
| `smoothstep` | Smoothstep | Use a smoothstep easing curve between palette stops. |
| `cubic` | Cubic | Use cubic interpolation between palette stops. |
| `cosine` | Cosine | Use cosine easing between palette stops. |
| `gamma_linear` | Gamma Linear | Blend in a gamma-aware linearized space. |
| `dithered_linear` | Dithered Linear | Use linear blending with dithering behavior. |

#### `color_mode`

| Option id | Display name | Meaning |
|---|---|---|
| `rainbow_time` | Rainbow Over Time | Active color advances through the hue wheel over time. |
| `rainbow_space` | Rainbow Across Segment | Active color varies spatially across the segment. |
| `random_per_pass` | Random Per Pass | A new random color is chosen for each wipe, sweep, or comparable full-cycle traversal. |
| `random_per_event` | Random Per Event | Each sparkle, burst, or spawn event can choose its own random color. |
| `warm_flicker` | Warm Flicker | Active color stays in a warm candle or fire-like range. |

Palette role note:

- Palette-derived looks are not `color_mode` values; they are the default behavior of palette-aware families.
- If a family needs a stable accent or secondary palette role, document that through fixed palette-role defaults or explicit parameters such as `foreground_anchor` and `background_anchor`.
- Keep `color_mode` for procedural or random color-generation choices only; do not reintroduce palette-valued enum options or global primary/secondary color slots.

#### `mirror_mode`

| Option id | Display name | Meaning |
|---|---|---|
| `single` | Single | One active band or head moves without mirrored partners. |
| `dual_opposed` | Dual Opposed | Two active bands or heads move as mirrored opposites. |
| `bounce_reflect` | Bounce Reflect | Motion reverses direction at the segment ends. |
| `one_way_reset` | One-Way Reset | Motion runs in one direction and restarts at the origin. |
| `bounce_refill` | Bounce Refill | A travelling boundary sweeps forward and then returns using the opposite fill state. |

#### `waveform`

| Option id | Display name | Meaning |
|---|---|---|
| `sine` | Sine | Smooth symmetric oscillation. |
| `triangle` | Triangle | Linear rise and linear fall. |
| `saw` | Saw | Ramped rise with stepped reset or equivalent sawtooth motion. |
| `pulse` | Pulse | Hard gated on/off envelope. |
| `eased_breathe` | Eased Breathe | Slower inhale/exhale-style pulse with softened ends. |

First-wave guidance:

- Phase D effects should use only the subset they actually need and should lock hidden preset choices instead of exposing mode enums prematurely.
- The ids above should still be treated as the canonical shared vocabulary once the corresponding parameters become user-visible.

### Confirmed WLED Shared-Core Families

| PicoLED core | WLED registrations sharing the core | Consolidation note |
|---|---|---|
| `blink_gate` | `Blink`, `Blink Rainbow`, `Strobe`, `Strobe Rainbow` | One gated on/off engine. WLED varies foreground color source and lit-window style. |
| `wipe_travel` | `Wipe`, `Sweep`, `Wipe Random`, `Sweep Random` | One travelling boundary engine. WLED varies direction behavior and random per-pass color choice. |
| `scan_bounce` | `Scan`, `Scan Dual` | One bouncing band engine with optional mirrored partner. |
| `theater_crawl` | `Theater`, `Theater Rainbow` | One stepped crawl engine with different foreground color sources. |
| `running_wave` | `Running`, `Running Dual`, `Saw` | One repeated-wave engine with different waveform and mirroring presets. |
| `scanner_trail` | `Scanner`, `Scanner Dual` | One bouncing scanner-head engine with fade-out trail. |
| `fireworks_burst` | `Fireworks`, `Fireworks audio` | One burst-and-blur engine; audio remains deferred work. |
| `meteor_trail` | `Meteor`, `Meteor Smooth` | One moving-head trail engine with different decay/smoothing rules. |
| `ripple_field` | `Ripple`, `Ripple Rainbow` | One ripple propagation engine with different background strategies. |
| `twinklefox_family` | `Twinklefox`, `Twinklecat` | One seeded twinkle-envelope engine with different envelope presets. |
| `pattern_fill` | `Solid Pattern`, `Solid Pattern Tri` | One repeated-pattern concept with different color layouts. |
| `spot_field` | `Spots`, `Spots Fade` | One hotspot field with static versus time-modulated thresholding. |
| `flicker_family` | `Candle`, `Candle Multi` | One candle-flicker engine with different numbers of independent flicker instances. |

### PicoLED Family Design Map

#### Phase D Baseline Families

| PicoLED core | Registrations to expose | Canonical parameters | Registration-level presets |
|---|---|---|---|
| `fill` | `fill` this is the default registration but the catalog needs an exposed selectable instance | `phase_rate`, `travel_rate`, `edge_softness`, `background_mode`, `wrap_mode`, `blend_mode` when those behaviors are exposed | `DefaultEffect`  whould be renamed to `FillEffect` and updated with all the appropriate parameters; a solid look comes from choosing a solid palette; palette-scroll behavior is the same family with nonzero `phase_rate`; gradient behavior is the same family with travelling transition parameters; explicit wrap and blend controls should follow the runtime palette sampling contract; do not add separate `solid`, `palette`, or `gradient` registrations |
| `blink_gate` | one parameterized `blink` registration | `cycle_rate`, `lit_fraction`, `color_mode`, `background_mode` | rainbow blink and strobe-like behavior should come from parameter choices or presets, not separate first-wave registrations |
| `pulse_mix` | one parameterized `pulse` family, with optional curated `breathe` and `fade` presets if the catalog needs them | `cycle_rate`, `background_mode`, `blend_amount`, `waveform` | `breathe` and `fade` differ by waveform and floor behavior, not by a different engine |
| `wipe_travel` | one parameterized `wipe` family | `travel_rate`, `edge_softness`, `background_mode`, `color_mode`, `mirror_mode` | sweep, refill, and random-per-pass variants should come from parameters or presets rather than separate ids |
| `hue_fill_cycle` | `colorloop` | `phase_rate`, `blend_amount` | WLED's `Saturation` slider is really desaturation toward white, so PicoLED should expose this as color richness or white mix instead |
| `spatial_rainbow` | `rainbow` | `phase_rate`, `field_scale` | `field_scale` controls stripe density across the segment |

#### Phase E Motion And Sparkle Families

| PicoLED core | Registrations to expose | Canonical parameters | Registration-level presets |
|---|---|---|---|
| `scan_bounce` | one parameterized `scan` family | `travel_rate`, `band_width`, `background_mode`, `mirror_mode` | mirrored or dual behavior should come from `mirror_mode`, not a second id |
| `theater_crawl` | one parameterized `theater` family | `travel_rate`, `band_width`, `gap_width`, `color_mode`, `background_mode` | rainbow behavior should come from `color_mode` or a preset, not a second id; non-rainbow forms should stay palette-derived via `palette` or `palette_accent` roles |
| `running_wave` | one parameterized `running` family | `travel_rate`, `field_scale`, `waveform`, `mirror_mode`, `background_mode` | saw and dual-counter-wave behavior should come from waveform or mirroring parameters rather than separate ids |
| `chase_runner` | one parameterized `chase` family | `travel_rate`, `band_width`, `color_mode`, `background_mode`, `segment_count` | random, rainbow, and multi-band variants should come from parameters or presets rather than separate ids; palette-driven variants should differ by sampling role, not by nonexistent fixed colors |
| `scanner_trail` | one parameterized `scanner` family | `travel_rate`, `trail_decay`, `mirror_mode`, `background_mode`, `color_mode` | lighthouse and dual behavior should come from parameters or presets rather than separate ids; the head and any retained background should stay palette-derived unless the family is explicitly procedural |
| `sinelon_trail` | one parameterized `sinelon` family | `travel_rate`, `trail_decay`, `mirror_mode`, `color_mode`, `density` | dual, rainbow, and juggle-like multi-head behavior should come from parameters or presets rather than separate ids |
| `sparkle_overlay` | one parameterized sparkle/glitter overlay family | `spawn_rate`, `density`, `background_mode`, `color_mode`, `background_level` | sparkle-dark, sparkle-plus, glitter, and solid-glitter behavior should come from parameters, palette-derived background choices, or presets rather than separate ids |
| `twinkle_decay` | one parameterized `twinkle` family | `spawn_rate`, `trail_decay`, `density`, `color_mode`, `background_mode` | fairytwinkle, colortwinkles, and twinkleup behavior should come from parameters or presets rather than separate ids; palette-aware forms should vary by accent sampling strategy rather than fixed color slots |
| `twinklefox_family` | one parameterized `twinklefox` family | `twinkle_rate`, `density`, `background_mode`, `color_mode`, `smoothing` | sharper envelopes and reverse fades should come from parameters or presets rather than separate ids |

#### Phase F Atmosphere And Showcase Families

| PicoLED core | Registrations to expose | Canonical parameters | Registration-level presets |
|---|---|---|---|
| `flicker_family` | one parameterized warm-flicker family | `cycle_rate`, `flicker_depth`, `density`, `background_mode`, `color_mode` | fire-flicker, candle, and candle-multi behavior should come from parameters or presets rather than separate ids |
| `fireworks_burst` | one parameterized burst family | `spawn_rate`, `trail_decay`, `background_mode`, `color_mode` | rain-like directional drift and later audio-reactive behavior should layer on through parameters or adjacent presets rather than separate ids |
| `ballistic_dots` | one parameterized ballistic-dots family | `spawn_rate`, `density`, `trail_decay`, `mirror_mode`, `color_mode` | bouncing-balls, rolling-balls, and fireworks-1d behavior should come from shared motion parameters or presets rather than separate ids |
| `ripple_field` | one parameterized ripple/wave family | `spawn_rate`, `wave_count`, `travel_rate`, `trail_decay`, `background_mode`, `color_mode` | ripple-rainbow and lake-like presentations should come from parameters or presets unless lake proves visually distinct enough to justify its own id |
| `noise_field` | one parameterized `noise` family | `phase_rate`, `field_scale`, `blend_amount`, `color_mode` | the main differences are coordinate motion and palette-index mapping, which should be expressed as parameters or presets rather than separate ids |
| `percent_fill` | `percent` | `fill_level`, `travel_rate`, `background_mode`, `color_mode` | WLED's `One color` checkbox is a fill-color mode choice, not a unique algorithm |
| `pattern_fill` | one parameterized `pattern_fill` family | `segment_width`, `gap_width`, `color_mode`, `background_mode` | tri-color and comparable layout variants should come from parameters or presets rather than separate ids; if multiple stable palette roles are needed, prefer `foreground_anchor` and `background_anchor` over ad hoc color slots |
| `spot_field` | one parameterized `spots` family | `segment_count`, `segment_width`, `phase_rate`, `background_mode`, `trail_decay` | fade and animated-threshold behavior should come from parameters or presets rather than separate ids |

### Phase D First-Wave Descriptor Plan

The first `effects.core` wave should keep its parameter surface intentionally small and use it to prove naming consistency.

| Registration | Shared core | Planned parameters | Notes |
|---|---|---|---|
| `fill` | `fill` | `phase_rate`, `travel_rate`, `edge_softness`, `background_mode`, `wrap_mode`, `blend_mode` as needed | One fill-style registration is enough if the catalog needs an explicit selectable entry at all. Zero motion is the default/fallback fill behavior; a solid look comes from palette choice; palette-scroll and gradient-like motion are parameterized forms of the same registration, and palette sampling should use explicit wrap and blend policies rather than implicit defaults. |
| `blink` | `blink_gate` | `cycle_rate`, `lit_fraction`, `background_mode` | Foreground color and strobe-like behavior should come from parameters or presets, not duplicate ids. In PicoLED, palette-derived blink variants should stay fixed by registration or explicit anchor parameters rather than public `palette` or `palette_accent` color-mode options. `background_mode` should use the shared fill-style enum: `off`, `palette_fill`, or `palette_accent`. |
| `breathe` | `pulse_mix` | `cycle_rate`, `blend_amount`, `background_mode` | Lock `waveform=eased_breathe`. |
| `fade` | `pulse_mix` | `cycle_rate`, `blend_amount`, `background_mode` | Lock `waveform=triangle` or equivalent symmetric pulse. |
| `wipe` | `wipe_travel` | `travel_rate`, `edge_softness`, `background_mode` | Lock `mirror_mode=one_way_reset`. The default foreground should stay palette-derived without a palette-valued `color_mode` enum. |
| `sweep` | `wipe_travel` | `travel_rate`, `edge_softness`, `background_mode` | Lock `mirror_mode=bounce_refill`. The default foreground should stay palette-derived without a palette-valued `color_mode` enum. |
| `colorloop` | `hue_fill_cycle` | `phase_rate`, `blend_amount` | Expose white-mix richness, not WLED's `Saturation` wording. Review whether palette selection should be disabled if the final implementation is pure hue-wheel generation. |
| `rainbow` | `spatial_rainbow` | `phase_rate`, `field_scale` | `field_scale` controls stripe density. Review whether palette selection should be disabled if the final implementation is pure procedural rainbow. |

Descriptor-shaping guidance:

- Prefer enums for `background_mode`, `color_mode`, `mirror_mode`, and `waveform`.
- Do not expose palette roles such as `palette` or `palette_accent` as `color_mode` options; keep those as fixed family defaults or explicit anchor parameters.
- Prefer registration presets over public booleans for WLED variant quirks.
- If one extra first-wave control is needed, prefer a visible family behavior such as `edge_softness` or `lit_fraction`, not a compatibility artifact.

### Phase E Motion And Sparkle Descriptor Proposal

| Registration | Shared core | Proposed parameters | Palette-role defaults | Notes |
|---|---|---|---|---|
| `scan` | `scan_bounce` | `travel_rate`, `band_width`, `mirror_mode`, `background_mode` | Active band should default to a fixed `palette_accent` role; background should usually be `off` or `palette_fill` | `Scan Dual` should lock `mirror_mode=dual_opposed`; only add `foreground_anchor` later if one accent sample is not enough |
| `theater` | `theater_crawl` | `travel_rate`, `band_width`, `gap_width`, `background_mode` | Lit windows should default to a fixed `palette_accent` role; gaps should default to `off` or `palette_fill` | Rainbow variants should be presets until locked or hidden parameters exist; non-rainbow forms should remain palette-derived |
| `running` | `running_wave` | `travel_rate`, `field_scale`, `waveform`, `mirror_mode`, `background_mode` | The moving waveform should default to direct palette sampling; background should usually be `palette_fill` | `Saw` should be a locked `waveform=saw` preset; mirrored forms should come from `mirror_mode` |
| `chase` | `chase_runner` | `travel_rate`, `band_width`, `segment_count`, `background_mode` | Chase heads should default to a fixed `palette_accent` role; background should usually be `off` or `palette_fill` | Random and rainbow forms should remain presets until locked or hidden procedural color-mode parameters exist; multi-band forms should come from `segment_count` |
| `scanner` | `scanner_trail` | `travel_rate`, `trail_decay`, `mirror_mode`, `background_mode` | Scanner head should default to a fixed `palette_accent` role; retained trail/background should default to `off` or a low-level `palette_fill` | `Lighthouse` should be a preset over the same family; add `background_level` only if retained fill needs separate intensity control |
| `sinelon` | `sinelon_trail` | `travel_rate`, `trail_decay`, `mirror_mode`, `density` | Moving heads should default to a fixed `palette_accent` role; no persistent background is required by default | Dual and juggle-like forms should come from `mirror_mode` and `density`; rainbow forms should remain presets until hidden parameter support exists |
| `sparkle` | `sparkle_overlay` | `spawn_rate`, `density`, `background_mode`, `background_level` | Background should default to `palette_fill`; sparkles should default to a fixed `palette_accent` role | `Glitter`, `Solid Glitter`, and random-per-event variants should remain presets; a solid-looking preset should come from a single-color palette, not a separate solid-color state |
| `twinkle` | `twinkle_decay` | `spawn_rate`, `trail_decay`, `density`, `background_mode` | Twinkles should default to a fixed `palette_accent` role; background should default to `off` or `palette_fill` | `Colortwinkles` should differ by palette-role or random-event policy, not by a new engine |
| `twinklefox` | `twinklefox_family` | `twinkle_rate`, `density`, `smoothing`, `background_mode` | Twinkle envelopes should default to a fixed `palette_accent` role; background should default to `palette_fill` | Reverse or sharper-envelope forms should come from presets; if a second stable role is needed, use `background_anchor` rather than fixed secondary color semantics |

---

## 1D Effects (Non-Audio)

| # | Handler | Metadata | Registration |
|---|---------|----------|--------------|
| 1 | `mode_static()` | Solid | [FX.cpp:12116](wled00/FX.cpp#L12116) |

---

## 1D non-audio effects

| # | Handler | Metadata | Registration |
|---|---------|----------|--------------|
| 2 | `mode_blink()` | Blink@!,Duty cycle;!,!;!;01 | [FX.cpp:12125](wled00/FX.cpp#L12125) |
| 3 | `mode_breath()` | Breathe@!;!,!;!;01 | [FX.cpp:12126](wled00/FX.cpp#L12126) |
| 4 | `mode_color_wipe()` | Wipe@!,!;!,!;! | [FX.cpp:12127](wled00/FX.cpp#L12127) |
| 5 | `mode_color_wipe_random()` | Wipe Random@!;;! | [FX.cpp:12128](wled00/FX.cpp#L12128) |
| 6 | `mode_random_color()` | Random Colors@!,Fade time;;!;01 | [FX.cpp:12129](wled00/FX.cpp#L12129) |
| 7 | `mode_color_sweep()` | Sweep@!,!;!,!;! | [FX.cpp:12130](wled00/FX.cpp#L12130) |
| 8 | `mode_dynamic()` | Dynamic@!,!,,,,Smooth;;! | [FX.cpp:12131](wled00/FX.cpp#L12131) |
| 9 | `mode_rainbow()` | Colorloop@!,Saturation;;!;01 | [FX.cpp:12132](wled00/FX.cpp#L12132) |
| 10 | `mode_rainbow_cycle()` | Rainbow@!,Size;;! | [FX.cpp:12133](wled00/FX.cpp#L12133) |
| 11 | `mode_scan()` | Scan@!,# of dots,,,,,Overlay;!,!,!;! | [FX.cpp:12134](wled00/FX.cpp#L12134) |
| 12 | `mode_dual_scan()` | Scan Dual@!,# of dots,,,,,Overlay;!,!,!;! | [FX.cpp:12135](wled00/FX.cpp#L12135) |
| 13 | `mode_fade()` | Fade@!;!,!;!;01 | [FX.cpp:12136](wled00/FX.cpp#L12136) |
| 14 | `mode_theater_chase()` | Theater@!,Gap size;!,!;! | [FX.cpp:12137](wled00/FX.cpp#L12137) |
| 15 | `mode_theater_chase_rainbow()` | Theater Rainbow@!,Gap size;,!;! | [FX.cpp:12138](wled00/FX.cpp#L12138) |
| 16 | `mode_running_lights()` | Running@!,Wave width;!,!;! | [FX.cpp:12139](wled00/FX.cpp#L12139) |
| 17 | `mode_saw()` | Saw@!,Width;!,!;! | [FX.cpp:12140](wled00/FX.cpp#L12140) |
| 18 | `mode_twinkle()` | Twinkle@!,!;!,!;!;;m12=0 | [FX.cpp:12141](wled00/FX.cpp#L12141) |
| 19 | `mode_dissolve()` | Dissolve@Repeat speed,Dissolve speed,,,,Random;!,!;! | [FX.cpp:12142](wled00/FX.cpp#L12142) |
| 20 | `mode_dissolve_random()` | Dissolve Rnd@Repeat speed,Dissolve speed;,!;! | [FX.cpp:12143](wled00/FX.cpp#L12143) |
| 21 | `mode_sparkle()` | Sparkle@!,,,,,,Overlay;!,!;!;;m12=0 | [FX.cpp:12144](wled00/FX.cpp#L12144) |
| 22 | `mode_flash_sparkle()` | Sparkle Dark@!,!,,,,,Overlay;Bg,Fx;!;;m12=0 | [FX.cpp:12145](wled00/FX.cpp#L12145) |
| 23 | `mode_hyper_sparkle()` | Sparkle+@!,!,,,,,Overlay;Bg,Fx;!;;m12=0 | [FX.cpp:12146](wled00/FX.cpp#L12146) |
| 24 | `mode_strobe()` | Strobe@!;!,!;!;01 | [FX.cpp:12147](wled00/FX.cpp#L12147) |
| 25 | `mode_strobe_rainbow()` | Strobe Rainbow@!;,!;!;01 | [FX.cpp:12148](wled00/FX.cpp#L12148) |
| 26 | `mode_multi_strobe()` | Strobe Mega@!,!;!,!;!;01 | [FX.cpp:12149](wled00/FX.cpp#L12149) |
| 27 | `mode_blink_rainbow()` | Blink Rainbow@Frequency,Blink duration;!,!;!;01 | [FX.cpp:12150](wled00/FX.cpp#L12150) |
| 28 | `mode_android()` | Android@!,Width;!,!;!;;m12=1 | [FX.cpp:12151](wled00/FX.cpp#L12151) |
| 29 | `mode_chase_color()` | Chase@!,Width;!,!,!;! | [FX.cpp:12152](wled00/FX.cpp#L12152) |
| 30 | `mode_chase_random()` | Chase Random@!,Width;!,,!;! | [FX.cpp:12153](wled00/FX.cpp#L12153) |
| 31 | `mode_chase_rainbow()` | Chase Rainbow@!,Width;!,!;! | [FX.cpp:12154](wled00/FX.cpp#L12154) |
| 32 | `mode_chase_flash()` | Chase Flash@!;Bg,Fx;! | [FX.cpp:12155](wled00/FX.cpp#L12155) |
| 33 | `mode_chase_flash_random()` | Chase Flash Rnd@!;!,!;! | [FX.cpp:12156](wled00/FX.cpp#L12156) |
| 34 | `mode_chase_rainbow_white()` | Rainbow Runner@!,Size;Bg;! | [FX.cpp:12157](wled00/FX.cpp#L12157) |
| 35 | `mode_colorful()` | Colorful@!,Saturation;1,2,3;! | [FX.cpp:12158](wled00/FX.cpp#L12158) |
| 36 | `mode_traffic_light()` | Traffic Light@!,US style;,!;! | [FX.cpp:12159](wled00/FX.cpp#L12159) |
| 37 | `mode_color_sweep_random()` | Sweep Random@!;;! | [FX.cpp:12160](wled00/FX.cpp#L12160) |
| 38 | `mode_running_color()` | Chase 2@!,Width;!,!;! | [FX.cpp:12161](wled00/FX.cpp#L12161) |
| 39 | `mode_aurora()` | Aurora@!,!;1,2,3;!;;sx=24,pal=50 | [FX.cpp:12162](wled00/FX.cpp#L12162) |
| 40 | `mode_running_random()` | Stream ☾@!,Zone size;;! | [FX.cpp:12163](wled00/FX.cpp#L12163) |
| 41 | `mode_larson_scanner()` | Scanner@!,Fade rate;!,!;!;;m12=0 | [FX.cpp:12164](wled00/FX.cpp#L12164) |
| 42 | `mode_comet()` | Lighthouse@!,Fade rate;!,!;! | [FX.cpp:12165](wled00/FX.cpp#L12165) |
| 43 | `mode_fireworks()` | Fireworks@,Frequency;!,!;!;12;ix=192,pal=11 | [FX.cpp:12166](wled00/FX.cpp#L12166) |
| 44 | `mode_rain()` | Rain@!,Spawning rate;!,!;!;12;ix=128,pal=0 | [FX.cpp:12167](wled00/FX.cpp#L12167) |
| 45 | `mode_tetrix()` | Tetrix@!,Width,,,,One color;!,!;!;1.5d;sx=0,ix=0,pal=11,m12=1 | [FX.cpp:12168](wled00/FX.cpp#L12168) |
| 46 | `mode_fire_flicker()` | Fire Flicker@!,!;!;!;01;pal=0 | [FX.cpp:12169](wled00/FX.cpp#L12169) |
| 47 | `mode_gradient()` | Gradient@!,Spread;!,!;!;;ix=16 | [FX.cpp:12170](wled00/FX.cpp#L12170) |
| 48 | `mode_loading()` | Loading@!,Fade;!,!;!;;ix=16 | [FX.cpp:12171](wled00/FX.cpp#L12171) |
| 49 | `rolling_balls()` | Rolling Balls@!,# of balls,,,,Collisions,Overlay;!,!,!;!;1;m12=1 | [FX.cpp:12172](wled00/FX.cpp#L12172) |
| 50 | `mode_fairy()` | Fairy@!,# of flashers;!,!;! | [FX.cpp:12174](wled00/FX.cpp#L12174) |
| 51 | `mode_two_dots()` | Two Dots@!,Dot size,,,,,Overlay;1,2,Bg;! | [FX.cpp:12175](wled00/FX.cpp#L12175) |
| 52 | `mode_fairytwinkle()` | Fairytwinkle@!,!;!,!;!;;m12=0 | [FX.cpp:12176](wled00/FX.cpp#L12176) |
| 53 | `mode_running_dual()` | Running Dual@!,Wave width;L,!,R;! | [FX.cpp:12177](wled00/FX.cpp#L12177) |
| 54 | `mode_image()` | Image@!,Blur,;;;12;sx=128,ix=0 | [FX.cpp:12179](wled00/FX.cpp#L12179) |
| 55 | `mode_tricolor_chase()` | Chase 3@!,Size;1,2,3;! | [FX.cpp:12181](wled00/FX.cpp#L12181) |
| 56 | `mode_tricolor_wipe()` | Tri Wipe@!;1,2,3;! | [FX.cpp:12182](wled00/FX.cpp#L12182) |
| 57 | `mode_tricolor_fade()` | Tri Fade@!;1,2,3;!;01 | [FX.cpp:12183](wled00/FX.cpp#L12183) |
| 58 | `mode_lightning()` | Lightning@!,!,,,,,Overlay;!,!;! | [FX.cpp:12184](wled00/FX.cpp#L12184) |
| 59 | `mode_icu()` | ICU@!,!,,,,,Overlay;!,!;! | [FX.cpp:12185](wled00/FX.cpp#L12185) |
| 60 | `mode_multi_comet()` | Multi Comet | [FX.cpp:12186](wled00/FX.cpp#L12186) |
| 61 | `mode_multi_comet_ar()` | Multi Comet audio ☾@Speed,Tail Length;!,!;!;1v;sx=160,ix=32,m12=7,si=1 | [FX.cpp:12187](wled00/FX.cpp#L12187) |
| 62 | `mode_dual_larson_scanner()` | Scanner Dual@!,Fade rate;!,!,!;!;;m12=0 | [FX.cpp:12188](wled00/FX.cpp#L12188) |
| 63 | `mode_random_chase()` | Stream 2 ☾@!;; | [FX.cpp:12189](wled00/FX.cpp#L12189) |
| 64 | `mode_oscillate()` | Oscillate | [FX.cpp:12190](wled00/FX.cpp#L12190) |
| 65 | `mode_pride_2015()` | Pride 2015@!;; | [FX.cpp:12191](wled00/FX.cpp#L12191) |
| 66 | `mode_juggle()` | Juggle@!,Trail;;!;;sx=64,ix=128 | [FX.cpp:12192](wled00/FX.cpp#L12192) |
| 67 | `mode_palette()` | Palette@Cycle speed;;!;;c3=0,o2=0 | [FX.cpp:12193](wled00/FX.cpp#L12193) |
| 68 | `mode_fire_2012()` | Fire 2012@Cooling,Spark rate,,2D Blur,Boost;;!;1.5d;sx=64,ix=160,c2=128,m12=1 | [FX.cpp:12194](wled00/FX.cpp#L12194) |
| 69 | `mode_colorwaves()` | Colorwaves@!,Hue;!;! | [FX.cpp:12195](wled00/FX.cpp#L12195) |
| 70 | `mode_bpm()` | Bpm@!;!;!;;sx=64 | [FX.cpp:12196](wled00/FX.cpp#L12196) |
| 71 | `mode_fillnoise8()` | Fill Noise@!;!;! | [FX.cpp:12197](wled00/FX.cpp#L12197) |
| 72 | `mode_noise16_1()` | Noise 1@!;!;! | [FX.cpp:12198](wled00/FX.cpp#L12198) |
| 73 | `mode_noise16_2()` | Noise 2@!;!;! | [FX.cpp:12199](wled00/FX.cpp#L12199) |
| 74 | `mode_noise16_3()` | Noise 3@!;!;! | [FX.cpp:12200](wled00/FX.cpp#L12200) |
| 75 | `mode_noise16_4()` | Noise 4@!;!;! | [FX.cpp:12201](wled00/FX.cpp#L12201) |
| 76 | `mode_colortwinkle()` | Colortwinkles@Fade speed,Spawn speed;;!;;m12=0 | [FX.cpp:12202](wled00/FX.cpp#L12202) |
| 77 | `mode_lake()` | Lake@!;Fx;! | [FX.cpp:12203](wled00/FX.cpp#L12203) |
| 78 | `mode_meteor()` | Meteor@!,Trail,,,,Gradient,,Smooth;;!;1 | [FX.cpp:12204](wled00/FX.cpp#L12204) |
| 79 | `mode_meteor_smooth()` | Meteor Smooth@!,Trail,,,,Gradient;;!;1 | [FX.cpp:12205](wled00/FX.cpp#L12205) |
| 80 | `mode_railway()` | Railway@!,Smoothness;1,2;! | [FX.cpp:12206](wled00/FX.cpp#L12206) |
| 81 | `mode_ripple()` | Ripple@!,Wave #,,,,,Overlay;,!;!;12 | [FX.cpp:12207](wled00/FX.cpp#L12207) |
| 82 | `mode_twinklefox()` | Twinklefox@!,Twinkle rate,,,,Cool;!,!;! | [FX.cpp:12208](wled00/FX.cpp#L12208) |
| 83 | `mode_twinklecat()` | Twinklecat@!,Twinkle rate,,,,Cool,Reverse;!,!;! | [FX.cpp:12209](wled00/FX.cpp#L12209) |
| 84 | `mode_halloween_eyes()` | Halloween Eyes@Duration,Eye fade time,,,,,Overlay;!,!;!;12 | [FX.cpp:12210](wled00/FX.cpp#L12210) |
| 85 | `mode_static_pattern()` | Solid Pattern@Fg size,Bg size;Fg,!;!;;pal=0 | [FX.cpp:12211](wled00/FX.cpp#L12211) |
| 86 | `mode_tri_static_pattern()` | Solid Pattern Tri@,Size;1,2,3;;;pal=0 | [FX.cpp:12212](wled00/FX.cpp#L12212) |
| 87 | `mode_spots()` | Spots@Spread,Width,,,,,Overlay;!,!;! | [FX.cpp:12213](wled00/FX.cpp#L12213) |
| 88 | `mode_spots_fade()` | Spots Fade@Speed,Width,,,,,Overlay;!,!;! | [FX.cpp:12214](wled00/FX.cpp#L12214) |
| 89 | `mode_glitter()` | Glitter@!,!,,,,,Overlay;1,2,Glitter color;!;;pal=0,m12=0 | [FX.cpp:12215](wled00/FX.cpp#L12215) |
| 90 | `mode_candle()` | Candle@!,!;!,!;!;01;sx=96,ix=224,pal=0 | [FX.cpp:12216](wled00/FX.cpp#L12216) |
| 91 | `mode_starburst()` | Fireworks Starburst@Chance,Fragments,,,,,Overlay;,!;!;;pal=11,m12=0 | [FX.cpp:12217](wled00/FX.cpp#L12217) |
| 92 | `mode_exploding_fireworks()` | Fireworks 1D@Gravity,Firing side;!,!;!;12;pal=11,ix=128 | [FX.cpp:12218](wled00/FX.cpp#L12218) |
| 93 | `mode_bouncing_balls()` | Bouncing Balls@Gravity,# of balls,,,,,Overlay;!,!,!;!;1.5d;m12=1 | [FX.cpp:12219](wled00/FX.cpp#L12219) |
| 94 | `mode_sinelon()` | Sinelon@!,Trail;!,!,!;! | [FX.cpp:12220](wled00/FX.cpp#L12220) |
| 95 | `mode_sinelon_dual()` | Sinelon Dual@!,Trail;!,!,!;! | [FX.cpp:12221](wled00/FX.cpp#L12221) |
| 96 | `mode_sinelon_rainbow()` | Sinelon Rainbow@!,Trail;,,!;! | [FX.cpp:12222](wled00/FX.cpp#L12222) |
| 97 | `mode_popcorn()` | Popcorn ☾@!,!,,,,,Overlay;!,!,!;!;1.5d;m12=1 | [FX.cpp:12223](wled00/FX.cpp#L12223) |
| 98 | `mode_drip()` | Drip ☾@Gravity,# of drips,Fall ratio,,,,Overlay;!,!;!;1.5d;c1=127,m12=1 | [FX.cpp:12224](wled00/FX.cpp#L12224) |
| 99 | `mode_plasma()` | Plasma@Phase,!;!;! | [FX.cpp:12225](wled00/FX.cpp#L12225) |
| 100 | `mode_percent()` | Percent@!,% of fill,,,,One color;!,!;! | [FX.cpp:12226](wled00/FX.cpp#L12226) |
| 101 | `mode_ripple_rainbow()` | Ripple Rainbow@!,Wave #;;!;12 | [FX.cpp:12227](wled00/FX.cpp#L12227) |
| 102 | `mode_heartbeat()` | Heartbeat@!,!;!,!;!;01;m12=1 | [FX.cpp:12228](wled00/FX.cpp#L12228) |
| 103 | `mode_pacifica()` | Pacifica@!,Angle;;!;;pal=51 | [FX.cpp:12229](wled00/FX.cpp#L12229) |
| 104 | `mode_candle_multi()` | Candle Multi@!,!;!,!;!;;sx=96,ix=224,pal=0 | [FX.cpp:12230](wled00/FX.cpp#L12230) |
| 105 | `mode_solid_glitter()` | Solid Glitter@,!;Bg,,Glitter color;;;m12=0 | [FX.cpp:12231](wled00/FX.cpp#L12231) |
| 106 | `mode_sunrise()` | Sunrise@Time [min],Width;;!;;sx=60 | [FX.cpp:12232](wled00/FX.cpp#L12232) |
| 107 | `mode_phased()` | Phased@!,!;!,!;! | [FX.cpp:12233](wled00/FX.cpp#L12233) |
| 108 | `mode_twinkleup()` | Twinkleup@!,Intensity;!,!;!;;m12=0 | [FX.cpp:12234](wled00/FX.cpp#L12234) |
| 109 | `mode_noisepal()` | Noise Pal@!,Scale;;! | [FX.cpp:12235](wled00/FX.cpp#L12235) |
| 110 | `mode_sinewave()` | Sine | [FX.cpp:12236](wled00/FX.cpp#L12236) |
| 111 | `mode_phased_noise()` | Phased Noise@!,!;!,!;! | [FX.cpp:12237](wled00/FX.cpp#L12237) |
| 112 | `mode_flow()` | Flow@!,Zones;;!;;m12=1 | [FX.cpp:12238](wled00/FX.cpp#L12238) |
| 113 | `mode_chunchun()` | Chunchun@!,Gap size;!,!;! | [FX.cpp:12239](wled00/FX.cpp#L12239) |
| 114 | `mode_dancing_shadows()` | Dancing Shadows@!,# of shadows;!;! | [FX.cpp:12240](wled00/FX.cpp#L12240) |
| 115 | `mode_washing_machine()` | Washing Machine@!,!;;! | [FX.cpp:12241](wled00/FX.cpp#L12241) |
| 116 | `mode_blends()` | Blends@Shift speed,Blend speed;;! | [FX.cpp:12243](wled00/FX.cpp#L12243) |
| 117 | `mode_tv_simulator()` | TV Simulator@!,!;;!;01 | [FX.cpp:12244](wled00/FX.cpp#L12244) |
| 118 | `mode_dynamic_smooth()` | Dynamic Smooth@!,!;;! | [FX.cpp:12245](wled00/FX.cpp#L12245) |

---

## 1D audio effects

| # | Handler | Metadata | Registration |
|---|---------|----------|--------------|
| 119 | `mode_pixels()` | Pixels@Fade rate,# of pixels;!,!;!;1v;m12=0,si=0 | [FX.cpp:12248](wled00/FX.cpp#L12248) |
| 120 | `mode_pixelwave()` | Pixelwave@!,Sensitivity;!,!;!;01v;ix=64,m12=2,si=0 | [FX.cpp:12249](wled00/FX.cpp#L12249) |
| 121 | `mode_partyjerk()` | Party jerk@Effect speed,Sensitivity,Color change speed,Effect speed active multiplier;!,!;!;1v;c1=8,c2=48,m12=0,si=0 | [FX.cpp:12250](wled00/FX.cpp#L12250) |
| 122 | `mode_juggles()` | Juggles@!,# of balls;!,!;!;01v;m12=0,si=0 | [FX.cpp:12251](wled00/FX.cpp#L12251) |
| 123 | `mode_matripix()` | Matripix ☾@!,Brightness,,,,Frequency Colors,Sound Pressure;!,!;!;1v;ix=96,m12=2,si=1 | [FX.cpp:12252](wled00/FX.cpp#L12252) |
| 124 | `mode_gravimeter()` | Gravimeter ☾@Rate of fall,Sensitivity,,,,Invert Palette,Sound Pressure,AGC debug;!,!;!;1v;ix=128,m12=2,si=0 | [FX.cpp:12253](wled00/FX.cpp#L12253) |
| 125 | `mode_plasmoid()` | Plasmoid@Phase,# of pixels;!,!;!;01v;sx=128,ix=80,pal=8,m12=0,si=0 | [FX.cpp:12254](wled00/FX.cpp#L12254) |
| 126 | `mode_puddles()` | Puddles@Fade rate,Puddle size;!,!;!;1v;m12=0,si=0 | [FX.cpp:12255](wled00/FX.cpp#L12255) |
| 127 | `mode_midnoise()` | Midnoise@Fade rate,Max. length;!,!;!;1v;sx=206,ix=128,m12=1,si=0 | [FX.cpp:12256](wled00/FX.cpp#L12256) |
| 128 | `mode_noisemeter()` | Noisemeter@Fade rate,Width;!,!;!;1v;;sx=248,ix=128,m12=2,si=0 | [FX.cpp:12257](wled00/FX.cpp#L12257) |
| 129 | `mode_freqwave()` | Freqwave@Speed,Sound effect,Low bin,High bin,Pre-amp,Musical Scale ☾;;;01f;c1=18,c2=48,m12=2,si=0 | [FX.cpp:12258](wled00/FX.cpp#L12258) |
| 130 | `mode_freqmatrix()` | Freqmatrix@Speed,Sound effect,Low bin,High bin,Sensitivity;;;01f;c1=18,c2=48,c3=6,m12=3,si=0 | [FX.cpp:12259](wled00/FX.cpp#L12259) |
| 131 | `mode_waterfall()` | Waterfall@!,Adjust color,Select bin,Volume (min);!,!;!;01f;c1=8,c2=48,m12=2,si=0 | [FX.cpp:12261](wled00/FX.cpp#L12261) |
| 132 | `mode_freqpixels()` | Freqpixels@Fade rate,Starting color and # of pixels;;;1f;sx=204,m12=0,si=0 | [FX.cpp:12262](wled00/FX.cpp#L12262) |
| 133 | `mode_noisefire()` | Noisefire@!,!;;;01v;m12=2,si=0 | [FX.cpp:12264](wled00/FX.cpp#L12264) |
| 134 | `mode_puddlepeak()` | Puddlepeak@Fade rate,Puddle size,Select bin,Volume (min);!,!;!;1v;c1=8,c2=48,m12=0,si=0 | [FX.cpp:12265](wled00/FX.cpp#L12265) |
| 135 | `mode_noisemove()` | Noisemove@Speed of perlin movement,Fade rate;!,!;!;01f;m12=0,si=0 | [FX.cpp:12266](wled00/FX.cpp#L12266) |
| 136 | `mode_perlinmove()` | Perlin Move@!,# of pixels,Fade rate;!,!;! | [FX.cpp:12268](wled00/FX.cpp#L12268) |
| 137 | `mode_ripplepeak()` | Ripple Peak@Fade rate,Max # of ripples,Select bin,Volume (min);!,!;!;1v;c1=8,c2=48,m12=0,si=0 | [FX.cpp:12269](wled00/FX.cpp#L12269) |
| 138 | `mode_freqmap()` | Freqmap@Fade rate,Starting color,,,,Smooth mover ☾;!,!;!;1f;sx=192,m12=0,si=0,o1=1 | [FX.cpp:12271](wled00/FX.cpp#L12271) |
| 139 | `mode_gravcenter()` | Gravcenter@Rate of fall,Sensitivity;!,!;!;1v;ix=128,m12=2,si=0 | [FX.cpp:12272](wled00/FX.cpp#L12272) |
| 140 | `mode_gravcentric()` | Gravcentric@Rate of fall,Sensitivity;!,!;!;1v;ix=128,m12=3,si=0 | [FX.cpp:12273](wled00/FX.cpp#L12273) |
| 141 | `mode_gravfreq()` | Gravfreq ☾@Rate of fall,Sensitivity;!,!;!;1f;ix=128,m12=0,si=0 | [FX.cpp:12274](wled00/FX.cpp#L12274) |
| 142 | `mode_DJLight()` | DJ Light@Speed,,,,,Candy Factory;;;01f;m12=2,si=0 | [FX.cpp:12275](wled00/FX.cpp#L12275) |
| 143 | `mode_blurz()` | Blurz Plus ☾@Fade rate,Blur,,,,FreqMap ☾,GEQ Scanner ☾,;!,Color mix;!;01f;sx=48,ix=127,m12=7,si=0 | [FX.cpp:12277](wled00/FX.cpp#L12277) |
| 144 | `mode_FlowStripe()` | Flow Stripe@Hue speed,Effect speed;;!;pal=11 | [FX.cpp:12279](wled00/FX.cpp#L12279) |
| 145 | `mode_wavesins()` | Wavesins@!,Brightness variation,Starting color,Range of colors,Color variation;!;! | [FX.cpp:12281](wled00/FX.cpp#L12281) |
| 146 | `mode_rocktaves()` | Rocktaves@;!,!;!;01f;m12=1,si=0 | [FX.cpp:12282](wled00/FX.cpp#L12282) |
| 147 | `mode_shimmer()` | Shimmer@Speed,Interval,Size,Granular,Flow,Zebra,Reverse,Sporadic;Fx,Bg,Cx;!;1;pal=15,sx=220,ix=10,c2=0,c3=0 | [FX.cpp:12283](wled00/FX.cpp#L12283) |
| 148 | `mode_popcorn_audio()` | Popcorn audio ☾@!,!,,,,,Overlay;!,!,!;!;1v,1.5d;m12=1 | [FX.cpp:12286](wled00/FX.cpp#L12286) |
| 149 | `mode_starburst_audio()` | Fw Starburst audio ☾@Chance,Fragments,,,,,Overlay;,!;!;1v;pal=11,m12=0 | [FX.cpp:12287](wled00/FX.cpp#L12287) |
| 150 | `mode_fireworks_audio()` | Fireworks audio ☾@,Frequency;!,!;!;1v,12;ix=192,pal=11 | [FX.cpp:12288](wled00/FX.cpp#L12288) |

---

## 2D  effects

| # | Handler | Metadata | Registration |
|---|---------|----------|--------------|
| 151 | `mode_2Dspaceships()` | Spaceships@!,Blur;;!;2 | [FX.cpp:12292](wled00/FX.cpp#L12292) |
| 152 | `mode_2Dcrazybees()` | Crazy Bees@!,Blur;;;2 | [FX.cpp:12293](wled00/FX.cpp#L12293) |
| 153 | `mode_2Dghostrider()` | Ghost Rider@Fade rate,Blur;;!;2 | [FX.cpp:12294](wled00/FX.cpp#L12294) |
| 154 | `mode_2Dfloatingblobs()` | Blobs@!,# blobs,Blur;!;!;2;c1=8 | [FX.cpp:12295](wled00/FX.cpp#L12295) |
| 155 | `mode_2Dscrollingtext()` | Scrolling Text@!,Y Offset,Trail,Font size,,Gradient,Overlay,Soft;!,!,Gradient;!;2;ix=128,c1=0,rev=0,mi=0,rY=0,mY=0 | [FX.cpp:12296](wled00/FX.cpp#L12296) |
| 156 | `mode_2Ddriftrose()` | Drift Rose@Fade,Blur,,,,,,Full Expand ☾;;;2 | [FX.cpp:12297](wled00/FX.cpp#L12297) |
| 157 | `mode_2Ddistortionwaves()` | Distortion Waves@!,Scale,,,,Fill,Zoom,Alt;;!;2;pal=0 | [FX.cpp:12298](wled00/FX.cpp#L12298) |
| 158 | `mode_2DGEQ()` | GEQ ☾@Fade speed,Ripple decay,# of bands,,,Color bars,Smooth bars ☾;!,,Peaks;!;12f;c1=255,c2=64,pal=11,si=0 | [FX.cpp:12300](wled00/FX.cpp#L12300) |
| 159 | `mode_2Dnoise()` | Noise2D@!,Scale;;!;2 | [FX.cpp:12302](wled00/FX.cpp#L12302) |
| 160 | `mode_2Dfirenoise()` | Firenoise@X scale,Y scale,,,,Palette;;!;2;pal=0 | [FX.cpp:12304](wled00/FX.cpp#L12304) |
| 161 | `mode_2Dsquaredswirl()` | Squared Swirl@,,,,Blur;;!;2 | [FX.cpp:12305](wled00/FX.cpp#L12305) |
| 162 | `mode_2Ddna()` | DNA@Scroll speed,Blur,Phases;;!;2 | [FX.cpp:12308](wled00/FX.cpp#L12308) |
| 163 | `mode_2Dmatrix()` | Matrix@!,Spawning rate,Trail,,,Custom color;Spawn,Trail;;2 | [FX.cpp:12309](wled00/FX.cpp#L12309) |
| 164 | `mode_2Dmetaballs()` | Metaballs@!;;!;2 | [FX.cpp:12310](wled00/FX.cpp#L12310) |
| 165 | `mode_2DFunkyPlank()` | Funky Plank@Scroll speed,,# of bands;;;2f;si=0 | [FX.cpp:12311](wled00/FX.cpp#L12311) |
| 166 | `mode_2DPulser()` | Pulser@!,Blur;;!;2 | [FX.cpp:12313](wled00/FX.cpp#L12313) |
| 167 | `mode_2DDrift()` | Drift@Rotation speed,Blur,,,,Twin,Smear;;!;2;ix=0 | [FX.cpp:12315](wled00/FX.cpp#L12315) |
| 168 | `mode_2DWaverly()` | Waverly ☾@Fade Rate,Amplification,,,,No Clouds,Sound Pressure,AGC debug;;!;2v;ix=64,si=0 | [FX.cpp:12316](wled00/FX.cpp#L12316) |
| 169 | `mode_2DSunradiation()` | Sun Radiation@Variance,Brightness;;;2 | [FX.cpp:12317](wled00/FX.cpp#L12317) |
| 170 | `mode_2DColoredBursts()` | Colored Bursts@Speed,# of lines,,,Blur,Gradient,,Dots;;!;2;c3=16 | [FX.cpp:12318](wled00/FX.cpp#L12318) |
| 171 | `mode_2DJulia()` | Julia@,Max iterations per pixel,X center,Y center,Area size,Soft Blur,Strong Blur,Show Center;!;!;2;ix=24,c1=128,c2=128,c3=16 | [FX.cpp:12319](wled00/FX.cpp#L12319) |
| 172 | `mode_2Dgameoflife()` | Game Of Life@!,Color Mutation ☾,Blur ☾,,,All Colors ☾,Overlay BG ☾,Wrap ☾;!,!;!;2;sx=56,ix=2,c1=128,o1=0,o2=0,o3=1 | [FX.cpp:12321](wled00/FX.cpp#L12321) |
| 173 | `mode_2Dtartan()` | Tartan@X scale,Y scale,,,Sharpness;;!;2 | [FX.cpp:12322](wled00/FX.cpp#L12322) |
| 174 | `mode_2DPolarLights()` | Polar Lights@!,Scale,,,,Use Palette,SuperSync, Blur;;!;2 | [FX.cpp:12323](wled00/FX.cpp#L12323) |
| 175 | `mode_2DSwirl()` | Swirl@!,Sensitivity,Blur;,Bg Swirl;!;2v;ix=64,si=0 | [FX.cpp:12324](wled00/FX.cpp#L12324) |
| 176 | `mode_2DLissajous()` | Lissajous ☾@X frequency,Fade rate,,,Speed,,,☾ Smooth Style;!;!;2;sx=64,c3=15 | [FX.cpp:12325](wled00/FX.cpp#L12325) |
| 177 | `mode_2DFrizzles()` | Frizzles@X frequency,Y frequency,Blur;;!;2 | [FX.cpp:12326](wled00/FX.cpp#L12326) |
| 178 | `mode_2DPlasmaball()` | Plasma Ball@Speed,,Fade,Blur;;!;2 | [FX.cpp:12327](wled00/FX.cpp#L12327) |
| 179 | `mode_2DHiphotic()` | Hiphotic@X scale,Y scale,,,Speed;!;!;2 | [FX.cpp:12329](wled00/FX.cpp#L12329) |
| 180 | `mode_2DSindots()` | Sindots@!,Dot distance,Fade rate,Blur;;!;2 | [FX.cpp:12330](wled00/FX.cpp#L12330) |
| 181 | `mode_2DDNASpiral()` | DNA Spiral@Scroll speed,Y frequency;;!;2 | [FX.cpp:12331](wled00/FX.cpp#L12331) |
| 182 | `mode_2DBlackHole()` | Black Hole@Fade rate,Outer Y freq.,Outer X freq.,Inner X freq.,Inner Y freq.;;;2 | [FX.cpp:12332](wled00/FX.cpp#L12332) |
| 183 | `mode_2Dsoap()` | Soap@!,Smoothness,Density;;!;2;pal=11 | [FX.cpp:12333](wled00/FX.cpp#L12333) |
| 184 | `mode_2Doctopus()` | Octopus@!,,Offset X,Offset Y,Legs, SuperSync,,RadialWave ☾;;!;2; | [FX.cpp:12334](wled00/FX.cpp#L12334) |
| 185 | `mode_2Dwavingcell()` | Waving Cell@!,Blur,Amplitude 1,Amplitude 2,Amplitude 3,,Flow;;!;2;ix=0 | [FX.cpp:12335](wled00/FX.cpp#L12335) |
| 186 | `mode_2DSnowFall()` | Snow Fall ☾@!,Spawn Rate,Despawn Rate,Blur,Sway Chance,Use Palette,Inverted Overlay,Prevent Overflow,;!,!;!;2;sx=128,ix=16,c1=17,c2=0,c3=0,o1=0,o2=0,o3=1 | [FX.cpp:12336](wled00/FX.cpp#L12336) |
| 187 | `mode_2DAkemi()` | Akemi@Color speed,Dance;Head palette,Arms & Legs,Eyes & Mouth;Face palette;2f;si=0 | [FX.cpp:12338](wled00/FX.cpp#L12338) |
| 188 | `mode_GEQLASER()` | GEQ 3D ☾@Speed,Front Fill,Horizon,Depth,Num Bands,Borders,Soft,;!,,Peaks;!;2f;sx=255,ix=228,c1=255,c2=255,c3=15,pal=11 | [FX.cpp:12340](wled00/FX.cpp#L12340) |
| 189 | `mode_2DPaintbrush()` | Paintbrush ☾@Oscillator Offset,# of lines,Fade Rate,,Min Length,Color Chaos,Anti-aliasing,Phase Chaos;!,,Peaks;!;2f;sx=160,ix=255,c1=80,c2=255,c3=0,pal=72,o1=0,o2=1,o3=0 | [FX.cpp:12342](wled00/FX.cpp#L12342) |
| 190 | `mode_particlevolcano()` | PS Volcano@Speed,Intensity,Move,Bounce,Spread,AgeColor,Walls,Collide;;!;2;pal=35,sx=208,ix=190,c1=0,c2=190,c3=16,o1=1 | [FX.cpp:12345](wled00/FX.cpp#L12345) |
| 191 | `mode_particlefire()` | PS Fire@Speed,Intensity,Flame Height,Wind,Spread,Smooth,Cylinder,Turbulence;;!;2;pal=35,sx=110,c1=110,c2=50,c3=31,o1=1 | [FX.cpp:12346](wled00/FX.cpp#L12346) |
| 192 | `mode_particlefireworks()` | PS Fireworks@Launches,Explosion Size,Fuse,Blur,Gravity,Cylinder,Ground,Fast;;!;2;pal=11,ix=200,sx=180,c1=196,c2=220,c3=10,o3=1 | [FX.cpp:12347](wled00/FX.cpp#L12347) |
| 193 | `mode_particlevortex()` | PS Vortex@Rotation Speed,Particle Speed,Arms,Flip,Nozzle,Smear,Direction,Random Flip;;!;2;pal=27,c1=200,c2=0,c3=0 | [FX.cpp:12348](wled00/FX.cpp#L12348) |
| 194 | `mode_particleperlin()` | PS Fuzzy Noise@Speed,Particles,Bounce,Friction,Scale,Cylinder,Smear,Collide;;!;2;pal=64,sx=50,ix=200,c1=130,c2=30,c3=5,o3=1 | [FX.cpp:12349](wled00/FX.cpp#L12349) |
| 195 | `mode_particlepit()` | PS Ballpit@Speed,Intensity,Size,Hardness,Saturation,Cylinder,Walls,Ground;;!;2;pal=11,sx=100,ix=220,c1=120,c2=130,c3=31,o3=1 | [FX.cpp:12350](wled00/FX.cpp#L12350) |
| 196 | `mode_particlebox()` | PS Box@!,Particles,Tilt,Hardness,Size,Random,Washing Machine,Sloshing;;!;2;pal=53,ix=50,c3=1,o1=1 | [FX.cpp:12351](wled00/FX.cpp#L12351) |
| 197 | `mode_particleattractor()` | PS Attractor@Mass,Particles,Size,Collide,Friction,AgeColor,Move,Swallow;;!;2;pal=9,sx=100,ix=82,c1=2,c2=0 | [FX.cpp:12352](wled00/FX.cpp#L12352) |
| 198 | `mode_particleimpact()` | PS Impact@Launches,!,Force,Hardness,Blur,Cylinder,Walls,Collide;;!;2;pal=0,sx=32,ix=85,c1=70,c2=130,c3=0,o3=1 | [FX.cpp:12353](wled00/FX.cpp#L12353) |
| 199 | `mode_particlewaterfall()` | PS Waterfall@Speed,Intensity,Variation,Collide,Position,Cylinder,Walls,Ground;;!;2;pal=9,sx=15,ix=200,c1=32,c2=160,o3=1 | [FX.cpp:12354](wled00/FX.cpp#L12354) |
| 200 | `mode_particlespray()` | PS Spray@Speed,!,Left/Right,Up/Down,Angle,Gravity,Cylinder/Square,Collide;;!;2v;pal=0,sx=150,ix=150,c1=220,c2=30,c3=21 | [FX.cpp:12355](wled00/FX.cpp#L12355) |
| 201 | `mode_particleGEQ()` | PS GEQ 2D@Speed,Intensity,Diverge,Bounce,Gravity,Cylinder,Walls,Floor;;!;2f;pal=0,sx=232,ix=200,c1=0,c3=9 | [FX.cpp:12356](wled00/FX.cpp#L12356) |
| 202 | `mode_particlecenterGEQ()` | PS GEQ Nova@Speed,Intensity,Rotation Speed,Color Change,Nozzle,,Direction;;!;2f;pal=13,ix=180,c1=0,c2=0,c3=8 | [FX.cpp:12357](wled00/FX.cpp#L12357) |
| 203 | `mode_particleghostrider()` | PS Ghost Rider@Speed,Spiral,Blur,Color Cycle,Spread,AgeColor,Walls;;!;2;pal=1,sx=70,ix=0,c1=220,c2=30,c3=21,o1=1 | [FX.cpp:12358](wled00/FX.cpp#L12358) |
| 204 | `mode_particleblobs()` | PS Blobs@Speed,Blobs,Size,Life,Blur,Wobble,Collide,Pulsate;;!;2v;sx=30,ix=64,c1=200,c2=130,c3=0,o3=1 | [FX.cpp:12359](wled00/FX.cpp#L12359) |
| 205 | `mode_particlegalaxy()` | PS Galaxy@!,!,Size,,Color,,Starfield,Trace;;!;2;pal=59,sx=80,c1=1,c3=4 | [FX.cpp:12360](wled00/FX.cpp#L12360) |
| 206 | `mode_particleDrip()` | PS DripDrop@Speed,!,Splash,Blur,Gravity,Rain,PushSplash,Smooth;,!;!;1;pal=0,sx=150,ix=25,c1=220,c2=30,c3=21 | [FX.cpp:12365](wled00/FX.cpp#L12365) |
| 207 | `mode_particlePinball()` | PS Pinball@Speed,!,Size,Blur,Gravity,Collide,Rolling,Position Color;,!;!;1;pal=0,ix=220,c2=0,c3=8,o1=1 | [FX.cpp:12366](wled00/FX.cpp#L12366) |
| 208 | `mode_particleDancingShadows()` | PS Dancing Shadows@Speed,!,Blur,Color Cycle,,Smear,Position Color,Smooth;,!;!;1;sx=100,ix=180,c1=0,c2=0 | [FX.cpp:12367](wled00/FX.cpp#L12367) |
| 209 | `mode_particleFireworks1D()` | PS Fireworks 1D@Gravity,Explosion,Firing side,Blur,Color,Colorful,Trail,Smooth;,!;!;1;c2=30,o1=1 | [FX.cpp:12368](wled00/FX.cpp#L12368) |
| 210 | `mode_particleSparkler()` | PS Sparkler@Move,!,Saturation,Blur,Sparklers,Slide,Bounce,Large;,!;!;1;pal=0,sx=255,c1=0,c2=0,c3=6 | [FX.cpp:12369](wled00/FX.cpp#L12369) |
| 211 | `mode_particleHourglass()` | PS Hourglass@Interval,!,Color,Blur,Gravity,Colorflip,Start,Fast Reset;,!;!;1;pal=34,sx=50,ix=200,c1=140,c2=80,c3=4,o1=1,o2=1,o3=1 | [FX.cpp:12370](wled00/FX.cpp#L12370) |
| 212 | `mode_particle1Dspray()` | PS Spray 1D@Speed(+/-),!,Position,Blur,Gravity(+/-),AgeColor,Bounce,Position Color;,!;!;1;sx=200,ix=220,c1=0,c2=0 | [FX.cpp:12371](wled00/FX.cpp#L12371) |
| 213 | `mode_particleBalance()` | PS 1D Balance@!,!,Hardness,Blur,Tilt,Position Color,Wrap,Random;,!;!;1;pal=18,c2=0,c3=4,o1=1 | [FX.cpp:12372](wled00/FX.cpp#L12372) |
| 214 | `mode_particleChase()` | PS Chase@!,Density,Size,Hue,Blur,Playful,,Position Color;,!;!;1;pal=11,sx=50,c2=5,c3=0 | [FX.cpp:12373](wled00/FX.cpp#L12373) |
| 215 | `mode_particleStarburst()` | PS Starburst@Chance,Fragments,Size,Blur,Cooling,Gravity,Colorful,Push;,!;!;1;pal=52,sx=150,ix=150,c1=120,c2=0,c3=21 | [FX.cpp:12374](wled00/FX.cpp#L12374) |
| 216 | `mode_particle1DGEQ()` | PS GEQ 1D@Speed,!,Size,Blur,,,,;,!;!;1f;pal=0,sx=50,ix=200,c1=0,c2=0,c3=0,o1=1,o2=1 | [FX.cpp:12375](wled00/FX.cpp#L12375) |
| 217 | `mode_particleFire1D()` | PS Fire 1D@!,!,Cooling,Blur;,!;!;1;pal=35,sx=100,ix=50,c1=80,c2=100,c3=28,o1=1,o2=1 | [FX.cpp:12376](wled00/FX.cpp#L12376) |
| 218 | `mode_particle1DsonicStream()` | PS Sonic Stream@!,!,Color,Blur,Bin,Mod,Filter,Push;,!;!;1f;c3=0,o2=1 | [FX.cpp:12377](wled00/FX.cpp#L12377) |
| 219 | `mode_particle1DsonicBoom()` | PS Sonic Boom@!,!,Color,Position,Bin,Mod,Filter,Blur;,!;!;1f;c2=63,c3=0,o2=1 | [FX.cpp:12378](wled00/FX.cpp#L12378) |
| 220 | `mode_particleSpringy()` | PS Springy@Stiffness,Damping,Density,Hue,Mode,Smear,XL,AR;,!;!;1f;pal=54,c2=0,c3=23 | [FX.cpp:12379](wled00/FX.cpp#L12379) |

---

## Palettes That Function as Effects

These palette IDs in `Segment::loadPalette()` ([FX_fcn.cpp](wled00/FX_fcn.cpp#L354)) generate or synthesize color data
at runtime rather than loading a static gradient — they behave like effects.

| Palette ID | Name | Type | Behavior |
|-----------|------|------|----------|
| 0 | Default | Mode-dependent | Remapped before selection depending on active effect |
| 1 | \* Random Smooth ☾ | Runtime random | Random 16-entry palette, regenerated every ~5 s with smooth interpolation |
| 2 | \* Color 1 | Synthesized | Uniform palette built from segment primary color (slot 0) |
| 3 | \* Colors 1&2 | Synthesized | Gradient between segment primary and secondary colors |
| 4 | \* Color Gradient | Synthesized | Tri-color gradient from all three segment slots |
| 5 | \* Colors Only | Synthesized | Segment colors with conditional bi/tri-color logic |
| 71 | Audio Responsive Ratio ☾ | Audio-reactive | FFT-driven palette (frequency ratio mapping) |
| 72 | Audio Responsive Hue ☾ | Audio-reactive | FFT-driven palette (hue mapping) |
| 73 | Audio Responsive Ramp ☾ | Audio-reactive | FFT-driven palette (ramp mapping) |
| 74 | \* Random Cycle | Runtime random | New random palette every ~5 s via blend transition |

Static gradient palettes (IDs 6–70) are stored in `gGradientPalettes[]` in [`wled00/palettes.h`](wled00/palettes.h).
Audio palettes are generated by `Segment::getAudioPalette()` in `wled00/FX_fcn.cpp`.


### Key Implementation Details

**Location:** [`wled00/FX_fcn.cpp`](wled00/FX_fcn.cpp) - `Segment::loadPalette()` starting at [line 354](wled00/FX_fcn.cpp#L354)

**Audio-Reactive Palettes:** Generated via `Segment::getAudioPalette()` at [line ~1150](wled00/FX_fcn.cpp#L1150)

**Palette Access Pattern:**
1. Effect code calls `color_from_palette(index, ...)` 
2. Function queries loaded palette in segment's `_currentPalette`
3. If palette is "dynamic" (`loadPalette()` is called with ID 1, 71-74), the palette generates/updates on each call
4. Static palettes (IDs 6-70) load from `gGradientPalettes[]` in [`wled00/palettes.h`](wled00/palettes.h)

---

## Effect Implementation Architecture

### Function Signature

All effect handler functions follow this signature:

```cpp
void mode_name(Segment &seg) {
  // Implementation
}
```

### Key Components

**Segment Object** - Provides access to:
- `seg.colors[]` - Segment's configured primary/secondary/tertiary colors
- `seg.speed` - Speed parameter (0-255)
- `seg.intensity` - Intensity parameter (0-255)
- `seg.len()` - Number of LEDs in the segment
- `seg.lightlen()` - Actual renderable LED count
- `seg.aux0`, `seg.aux1` - 16-bit auxiliary state variables for per-frame updates
- `seg._currentPalette` - Active palette for this segment
- `seg.now` - Current frame time (milliseconds)

**Palette Integration** - Query current palette color:
```cpp
CRGB color = color_from_palette(palette_index, wrap, reverse, brightStretch);
```

### Effect Metadata Structure

Each effect has associated metadata string defining parameters. See [FX.h](wled00/FX.h) for `_data_FX_MODE_*` definitions.

### Rendering Dispatch

1. Main loop calls `Segment::run()` each frame
2. Effect function pointer in `_mode[]` array is invoked
3. Effect writes colors to segment buffer via `seg.setPixelColor(index, color)`
4. Segment buffer is rendered to hardware after all effects complete

---

## Build Configuration & Conditional Effects

### Compile-Time Feature Flags

- **`WLED_DISABLE_2D`** - Disables all 2D effects (reduces binary size ~50KB)
- **`WLED_DISABLE_PARTICLESYSTEM2D`** - Removes 2D particle system effects
- **`WLED_DISABLE_PARTICLESYSTEM1D`** - Removes 1D particle system effects
- **`WLED_ENABLE_GIF`** - Enables GIF image effect (requires extra setup)

Set these in `platformio_override.ini` or `platformio.ini` `build_flags` section.

---

## Additional Resources

- **Web UI Effect Selection:** Loaded from [`wled00/data/`](wled00/data/) - main interface communicates effect ID to firmware
- **JSON Effect Lists:** Generated at runtime via `/api/json/info` endpoint
- **Effect Documentation:** Community wiki and user-created effect guides explore parameters and use cases

---

**Last Updated:** February 2026
**WLED Version:** Current main branch
**Notes:** This reference is auto-generated from source analysis. Effect implementations may vary based on build configuration and enabled features.
