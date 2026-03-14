# PicoLED Effects Implementation Backlog

Purpose: build the effect subsystem from the current single-effect render seam into a kernel-owned, registry-backed `EffectManager` that integrates with the module system and ships its baseline effect catalog through a default-built `effects.core` module, using effect-registration tags for UI organization.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Audit Summary

The current codebase now has the minimal render seams plus the completed kernel-owned registration-layer foundation needed to continue effect work:

- `BaseEffect` exists and already owns per-instance runtime state (`renderedFrames`, resize hooks, frame interval).
- `RenderPipeline` can bind one effect instance per registered segment and already falls back to `DefaultEffect` when none is supplied.
- Palette integration is already present through `PaletteManager` and `RuntimePaletteInterface`, so effect work should build on stable palette ids rather than inventing a second color source path.
- Shared effect registration DTOs and typed parameter descriptor DTOs now exist as the starting point for the catalog/model work.
- A kernel-owned `EffectManager` now exists with ready-state guards, registration lookup, factory-based instance creation, source-module ownership tracking, catalog version tracking, kernel lifecycle integration, and native unit coverage.
- A shared `EffectModule` and `EffectRegistrar` contract now exists so `effects.*` modules can contribute their catalog slice during `configure` or `setup` while the kernel stamps stable source-module ownership.
- A baseline effect metadata query/read-model path now exists through `query.effect.catalog`, but active assignment/detail projection is still pending follow-on work.
- The current runtime model is still compiled-in and boot-registered: effect modules contribute their full catalog at boot, and individual effect definitions are not designed for runtime unload.
- A default-built first-party `effects.core` module now registers the shipped fallback/default effect, and the earlier `effects.motion`/`effects.sparkle`/`effects.atmosphere` split has been collapsed into tag-driven organization within `effects.core`.
- Configured render state now stores requested effect assignments separately from applied render state, and the render pipeline records resolved effect identity, source-module metadata, and fallback status for each live segment binding.
- `/api/effects` and adapter discovery metadata are still unimplemented, so effect selection is not yet a contract-backed control surface.

Module direction for this backlog:

- `EffectManager` should be a kernel-owned service, not a per-module registry.
- Effect definitions should be contributed through `effects.*` modules using one shared registration contract.
- The default firmware should ship one baseline `effects.core` module before any optional extension packs exist.
- UI organization for first-party effect families should come from effect-registration tags, not from splitting the baseline catalog across multiple built-in modules.
- The default-built effect module should be treated as a first-party runtime extension, not as a special non-module path that later has to be migrated.

Clone source for this backlog:

- Use WLED `FX.cpp` as an implementation reference and effect source inventory, not as an API or metadata model to copy verbatim.
- Prefer the 1D non-audio effect catalog first.
- Defer audio-reactive, 2D, GIF/image, and particle-system-heavy effects until the 1D registry and metadata contracts are stable.

Non-goals for this backlog:

- Do not replicate WLED's PROGMEM metadata strings or fixed speed/intensity/custom slider model.
- Do not block first-wave 1D effects on future 2D matrix support.
- Do not embed WLED segment-global mutable state patterns into PicoLED effect classes.
- Do not introduce effect-specific palette side effects when switching effects.
- Do not build a one-off built-in registration path that bypasses the module system for first-party effect packs.
- Do not design effect packs around runtime unload or reload semantics.

## Implementation Consolidation Rules

Use [12-effects-implementation-reference.md](../../vision-plan/12-effects-implementation-reference.md) as the source inventory and WLED behavior reference, but use this backlog as the design authority for how PicoLED should decompose the catalog.

- Treat WLED names as user-facing registrations, not as proof that each name deserves its own PicoLED engine class.
- Prefer one reusable implementation per motion or simulation pattern, with multiple registrations supplying fixed flags, fixed color-source modes, and different default parameter values.
- Prefer one user-facing registration per effect family when a small, understandable parameter set can express the meaningful variants. Add extra registrations only when they represent a genuinely different user mental model rather than a different default.
- Promote only user-meaningful controls into PicoLED parameter descriptors. If a WLED variant differs only by a hard-coded flag, palette default, or color source choice, model that as a registration preset rather than a new exposed parameter.
- Use one stable parameter id per behavior across the entire catalog. A user should see the same id and display name for the same concept whether it appears in `blink`, `wipe`, `scan`, `meteor`, or later module packs.
- Name parameters after what they do in the rendered output, not after WLED slider labels such as `speed`, `intensity`, `# of dots`, `Fade rate`, or `Overlay`.
- Any registration whose rendered output does not materially respond to palette choice must be called out explicitly during design review so the missing palette participation is addressed through palette generators, remappers, or palette-role sampling rather than by disabling palette selection.

## Canonical Parameter Vocabulary

The parameter ids below should be preferred across the effect backlog unless a later implementation proves that a narrower or broader name is needed.

| Parameter id | Display name | Meaning |
|---|---|---|
| `cycle_time_ms` | Cycle Time | Duration in milliseconds for one whole-effect temporal loop that does not move a feature across space, such as blink, breathe, fade, or candle flicker. Lower values repeat faster. |
| `travel_time_ms` | Travel Time | Duration in milliseconds for a moving boundary, head, or band to complete one travel path. Lower values move faster. |
| `phase_time_ms` | Phase Time | Duration in milliseconds for one palette, hue, or waveform phase cycle where the effect shape stays the same but the sampled color position moves. Lower values advance phase faster. |
| `lit_fraction` | Lit Fraction | Fraction of each cycle spent in the active or visibly lit state for gate or strobe families. |
| `band_width` | Band Width | Width of a lit band, moving head, or active region measured over the segment. Use instead of `size`, `width`, or `# of dots` when the effect draws one contiguous band. |
| `gap_width` | Gap Width | Distance between repeated lit bands or theater blocks. |
| `edge_softness` | Edge Softness | Transition softness at the leading or trailing boundary between two fills. Use for blended wipes and gradients. |
| `trail_decay` | Trail Decay | How quickly prior pixels fade behind a moving element. Lower values persist longer; higher values clear faster. |
| `spawn_time_ms` | Spawn Time | Average time in milliseconds between random events such as sparks, ripples, fireworks, or glitter flashes. Lower values spawn events more frequently. |
| `density` | Density | Approximate number of concurrent active elements, such as twinkles, spots, sparkles, or balls. |
| `fill_level` | Fill Level | Fraction or percentage of the segment that should be considered active or filled. |
| `segment_count` | Segment Count | Number of repeated logical groups, zones, or pattern slices across the segment. |
| `segment_width` | Segment Width | Width of each repeated logical group or pattern slice. |
| `blend_amount` | Blend Amount | Strength of blending between the palette-sampled foreground and a second color or background. |
| `background_level` | Background Level | Brightness or contribution of the background layer when the foreground is sparse or intermittent. |
| `twinkle_time_ms` | Twinkle Time | Duration in milliseconds of one twinkle envelope cycle, separate from twinkle count. Lower values twinkle faster. |
| `flicker_depth` | Flicker Depth | Amplitude of random brightness variation for fire, candle, or warm-flicker families. |
| `wave_count` | Wave Count | Number of simultaneous ripple or wavefront instances allowed at once. |
| `field_scale` | Field Scale | Spatial scale of a procedural field such as noise or broad palette waves. |
| `smoothing` | Smoothing | Toggle or enum controlling stepped versus interpolated motion or decay where both forms are meaningful variants. |
| `waveform` | Waveform | Enum describing the envelope or oscillator shape, such as sine, triangle, saw, pulse, or eased breathe. |
| `mirror_mode` | Mirror Mode | Enum describing whether motion is single-ended, mirrored, dual-opposed, or bounce-reflected. |
| `background_mode` | Background Mode | Enum describing whether the background is off, palette-filled, or another palette-derived layer. |
| `foreground_anchor` | Foreground Anchor | Palette-space anchor position for families that need one stable accent sample from the selected palette. |
| `background_anchor` | Background Anchor | Palette-space anchor position for families that need a second stable palette-derived role distinct from the foreground. |

Palette-only color model:

- PicoLED render state carries an active `paletteId` per segment, not WLED-style global `color1`/`color2` slots.
- A solid look comes from choosing a single-color palette, not from a separate primary-color state channel.
- If an effect needs more than one visible color role at once, those roles must come from distinct sampling strategies over the same active palette, hidden registration presets that lock different palette anchors, or effect-local procedural generation.
- Do not design shared effect parameters around nonexistent global primary or secondary colors.

Notes on vocabulary use:

- Prefer `travel_time_ms` for visible motion across the strip and `cycle_time_ms` for global pulsing.
- Prefer `phase_time_ms` when the animation is a color-index scroll over a static shape.
- Prefer `band_width`, `segment_width`, or `fill_level` instead of generic `size`.
- Prefer `density` only when the user is controlling approximate concurrency rather than a hard exact count.
- Use enum parameters for mode switches that change rendering semantics, not extra booleans with ambiguous names.

### Recommended Enum Option Sets

These option ids should be reused when Phase D and later effects start exposing enum-valued descriptors.

#### `background_mode`

| Option id | Display name | Meaning |
|---|---|---|
| `black` | Black | Background is solid black. |
| `white` | White | Background is solid white. |
| `fill` | Fill | Background samples the active palette across the segment using the family's normal palette-space mapping. |
| `fill_complimentary` | Fill Complimentary | Background samples the active palette across the segment, then inverts each supported channel of that sampled color. |
| `brightest` | Brightest | Background uses the brightest palette stop color. |
| `darkest` | Darkest | Background uses the darkest palette stop color. |
| `average` | Average | Background averages the palette stop colors component-wise. |
| `brightest_complimentary` | Brightest Complimentary | Background inverts the brightest palette stop color. |
| `darkest_complimentary` | Darkest Complimentary | Background inverts the darkest palette stop color. |
| `average_complimentary` | Average Complimentary | Background inverts the component-wise average of the palette stop colors. |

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

## Verified WLED Shared-Core Families

The following WLED families are already confirmed to share code paths in `FX.cpp` and should remain consolidated in PicoLED unless there is a strong reason to split them.

| PicoLED core | WLED registrations sharing the core | Consolidation note |
|---|---|---|
| `blink_gate` | `Blink`, `Blink Rainbow`, `Strobe`, `Strobe Rainbow` | One gated on/off engine. WLED varies foreground color source and whether the lit window is pulse-like or strobe-like. |
| `wipe_travel` | `Wipe`, `Sweep`, `Wipe Random`, `Sweep Random` | One travelling boundary engine. WLED varies sweep direction behavior and whether each pass chooses a random foreground color. |
| `scan_bounce` | `Scan`, `Scan Dual` | One bouncing band engine. WLED varies whether the band is mirrored on the opposite side. |
| `theater_crawl` | `Theater`, `Theater Rainbow` | One stepped crawl engine. WLED varies foreground color source only. |
| `running_wave` | `Running`, `Running Dual`, `Saw` | One repeated-wave engine. WLED varies wave shape and whether a mirrored counter-wave is drawn. |
| `scanner_trail` | `Scanner`, `Scanner Dual` | One bouncing scanner head with fade-out trail. WLED varies mirror behavior and optional second head color. |
| `fireworks_burst` | `Fireworks`, `Fireworks audio` | One burst-and-blur engine. Audio only changes spawn/color decisions and should stay deferred with audio-reactive work. |
| `meteor_trail` | `Meteor`, `Meteor Smooth` | One moving-head trail engine. WLED varies the decay rule and a smoothing flag. |
| `ripple_field` | `Ripple`, `Ripple Rainbow` | One ripple propagation engine. WLED varies the background fill strategy. |
| `twinklefox_family` | `Twinklefox`, `Twinklecat` | One seeded twinkle-envelope engine. WLED varies envelope shape plus a reverse toggle on `Twinklecat`. |
| `pattern_fill` | `Solid Pattern`, `Solid Pattern Tri` | One repeated-pattern concept with different color-source layouts. |
| `spot_field` | `Spots`, `Spots Fade` | One repeated hotspot field. WLED varies whether the hotspot intensity is static or time-modulated. |
| `flicker_family` | `Candle`, `Candle Multi` | One candle-flicker engine. WLED varies the number of independent flicker instances. |

## PicoLED Family Design Map

This section defines the intended PicoLED consolidation beyond the exact helper-sharing that WLED happens to use today.

### Phase D Baseline Families

| PicoLED core | Registrations to expose | Canonical parameters | Registration-level presets |
|---|---|---|---|
| `fill` | `fill` this is the default registration but the catalog needs an exposed selectable instance | `phase_time_ms`, `travel_time_ms`, `edge_softness`, `background_mode`, `wrap_mode`, `blend_mode` when those behaviors are exposed | `DefaultEffect`  whould be renamed to `FillEffect` and updated with all the appropriate parameters; a solid look comes from choosing a solid palette; palette-scroll behavior is the same family with nonzero `phase_time_ms`; gradient behavior is the same family with travelling transition parameters; explicit wrap and blend controls should follow the runtime palette sampling contract; do not add separate `solid`, `palette`, or `gradient` registrations |
| `blink_gate` | one parameterized `blink` registration | `cycle_time_ms`, `lit_fraction`, `background_mode` | palette-derived foreground roles should stay locked by registration or explicit anchor parameters rather than a public mode switch |
| `pulse_mix` | one parameterized `pulse` family, with optional curated `breathe` and `fade` presets if the catalog needs them | `cycle_time_ms`, `background_mode`, `blend_amount`, `waveform` | `breathe` and `fade` differ by waveform and floor behavior, not by a different engine |
| `wipe_travel` | one parameterized `wipe` family | `travel_time_ms`, `edge_softness`, `background_mode`, `mirror_mode` | sweep and refill variants should come from parameters or presets rather than separate ids |
| `hue_fill_cycle` | `colorloop` | `phase_time_ms`, `blend_amount` | WLED's `Saturation` slider is really desaturation toward white, so document this as color richness or white mix rather than saturation |

### Phase E Motion And Sparkle Families

Overlay note for this phase:

- Sparkle/glitter behavior should be modeled as an optional overlay assignment layered over a base effect or fill field, not as a standalone base-effect registration in the primary `effects.core` catalog.
- `Sparkle`, `Sparkle Dark`, `Sparkle+`, `Glitter`, and `Solid Glitter` should survive as overlay presets or named overlay defaults over the same shared sparkle/glitter overlay behavior.

| PicoLED core | Registrations to expose | Canonical parameters | Registration-level presets |
|---|---|---|---|
| `scan_bounce` | one parameterized `scan` family | `travel_time_ms`, `band_width`, `background_mode`, `mirror_mode` | mirrored or dual behavior should come from `mirror_mode`, not a second id |
| `theater_crawl` | one parameterized `theater` family | `travel_time_ms`, `band_width`, `gap_width`, `background_mode` | rainbow and non-rainbow forms should be distinct registrations or hidden presets rather than a shared mode switch |
| `running_wave` | one parameterized `running` family | `travel_time_ms`, `field_scale`, `waveform`, `mirror_mode`, `background_mode` | saw and dual-counter-wave behavior should come from waveform or mirroring parameters rather than separate ids |
| `chase_runner` | one parameterized `chase` family | `travel_time_ms`, `band_width`, `background_mode`, `segment_count` | random, rainbow, and multi-band variants should come from dedicated registrations, presets, or palette-role defaults rather than a shared mode switch |
| `scanner_trail` | one parameterized `scanner` family | `travel_time_ms`, `trail_decay`, `mirror_mode`, `background_mode` | lighthouse and dual behavior should come from parameters or presets rather than separate ids; the head and any retained background should stay palette-derived unless the family is explicitly procedural |
| `sinelon_trail` | one parameterized `sinelon` family | `travel_time_ms`, `trail_decay`, `mirror_mode`, `density` | dual, rainbow, and juggle-like multi-head behavior should come from separate registrations or presets rather than a shared mode switch |
| `sparkle_overlay` | overlay-only sparkle/glitter family, not a standalone base-effect registration | `spawn_time_ms`, `density`, `background_mode`, `background_level` | sparkle-dark, sparkle-plus, glitter, and solid-glitter behavior should come from overlay parameters, palette-derived background choices, or overlay presets rather than separate ids |
| `twinkle_decay` | one parameterized `twinkle` family | `spawn_time_ms`, `trail_decay`, `density`, `background_mode` | fairytwinkle, colortwinkles, and twinkleup behavior should come from parameters, presets, or event-policy choices rather than a shared mode switch |
| `twinklefox_family` | one parameterized `twinklefox` family | `twinkle_time_ms`, `density`, `background_mode`, `smoothing` | sharper envelopes and reverse fades should come from parameters or presets rather than separate ids |

### Phase F Atmosphere And Showcase Families

| PicoLED core | Registrations to expose | Canonical parameters | Registration-level presets |
|---|---|---|---|
| `flicker_family` | one parameterized warm-flicker family | `cycle_time_ms`, `flicker_depth`, `density`, `background_mode` | fire-flicker, candle, and candle-multi behavior should come from dedicated registrations, presets, or palette generators rather than a shared mode switch |
| `fireworks_burst` | one parameterized burst family | `spawn_time_ms`, `trail_decay`, `background_mode` | rain-like directional drift and later audio-reactive behavior should layer on through parameters or adjacent presets rather than separate ids |
| `ballistic_dots` | one parameterized ballistic-dots family | `spawn_time_ms`, `density`, `trail_decay`, `mirror_mode` | bouncing-balls, rolling-balls, and fireworks-1d behavior should come from shared motion parameters and registration defaults rather than a shared mode switch |
| `ripple_field` | one parameterized ripple/wave family | `spawn_time_ms`, `wave_count`, `travel_time_ms`, `trail_decay`, `background_mode` | ripple-rainbow and lake-like presentations should come from presets or dedicated registrations unless lake proves visually distinct enough to justify its own id |
| `noise_field` | one parameterized `noise` family | `phase_time_ms`, `field_scale`, `blend_amount` | the main differences are coordinate motion and palette-index mapping, which should be expressed as parameters or presets rather than separate ids |
| `percent_fill` | `percent` | `fill_level`, `travel_time_ms`, `background_mode` | WLED's `One color` checkbox should become a dedicated fill-role or preset choice, not a shared mode switch |
| `pattern_fill` | one parameterized `pattern_fill` family | `segment_width`, `gap_width`, `background_mode` | tri-color and comparable layout variants should come from parameters or presets rather than separate ids; if multiple stable palette roles are needed, prefer `foreground_anchor` and `background_anchor` over ad hoc color slots |
| `spot_field` | one parameterized `spots` family | `segment_count`, `segment_width`, `phase_time_ms`, `background_mode`, `trail_decay` | fade and animated-threshold behavior should come from parameters or presets rather than separate ids |

## Palette Participation Review Flags

Palette selection remains globally available. The effects below should be treated as explicit review points where the correct fix is likely additional palette generators, remappers, or palette-role strategies rather than internalizing color math inside the effect.

| Registration or family | Why current palette participation may be weak | Preferred design response |
|---|---|---|
| `colorloop` | Color is often modeled as procedural hue rotation rather than as motion through a user-selected palette. | Prefer a palette remap or hue-domain palette generator so palette selection stays meaningful while the effect still reads as a color loop. |
| `random_colors` and `dynamic` | Colors are synthesized or randomized rather than drawn from palette space. | Prefer random-event sampling constrained by the selected palette or by palette-derived generator modes instead of unconstrained internal random color synthesis. |
| warm or ember-biased `flicker_family` registrations | Warm candle or fire presets can collapse toward a hard-coded ember range. | Prefer warm, ember, or fire-biased palette generators so the effect remains palette-selectable while still landing in the expected visual family. |
| `sunrise` | A semantic sunrise ramp may want a solar gradient that is richer than a generic palette sample. | Prefer a sunrise-oriented palette generator or curated palette family rather than making sunrise ignore palette selection. |
| `tv_simulator` | Output is scene-synthesized screen color, not a normal palette browse interaction. | Prefer a TV-scene palette generator or palette-constrained scene synthesis if this effect stays in scope; otherwise keep it deferred rather than introducing a palette exception. |

## Parameter Naming Guidance For Backlog Execution

When implementing future tasks in this backlog:

- Start from the family-level parameter set above and only add a new parameter id when a visible behavior cannot be expressed cleanly with the existing vocabulary.
- Prefer enums such as `background_mode`, `mirror_mode`, and `waveform` over effect-specific booleans like `rainbow`, `dual`, `overlay`, `cool`, or `reverse`.
- Keep hard-coded WLED compatibility quirks in registration defaults, not in the public parameter schema.
- If two WLED effects differ only in default palette, default color source, or a hidden implementation flag, keep one PicoLED core and expose two registrations.
- If a future effect needs an exact count rather than an approximate density, introduce a count parameter with an explicit behavioral name such as `wave_count` or `ball_count` rather than overloading `density`.
- If palette choice does not materially affect the rendered result, treat that as a design gap to close with better palette generators, remappers, or palette-role defaults instead of introducing a palette-selection exception.

## Phase A - Kernel EffectManager and Registration Contracts

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-01 | done | Introduce core effect registration types (`EffectId`, registration DTO, factory seam) | none | Shared types can describe an effect independently from a live instance and without transport-specific JSON code |
| FX-02 | done | Define typed effect parameter descriptors and value schema DTOs | FX-01 | Effects can declare arbitrary typed parameters with ids, defaults, ranges, enum options, and clear palette participation semantics |
| FX-03 | done | Make palette participation mandatory in effect registrations and assignment models | FX-01, FX-02 | Runtime and future UI can assume every effect remains palette-selectable, while registrations whose rendering does not yet respond meaningfully to palette choice are treated as palette-generator or remapping follow-up work rather than special registration fields |
| FX-04 | done | Implement kernel-owned `EffectManager` with registration lookup, instance factory lifecycle, and catalog versioning | FX-01, FX-02, FX-03 | Kernel/runtime can enumerate effect registrations, instantiate effects by stable id, and track catalog changes caused by modules |
| FX-05 | done | Integrate `EffectManager` into kernel composition and startup ordering before module setup | FX-04 | Modules can register effect definitions during their configure/setup lifecycle through a ready kernel-owned service |
| FX-06 | done | Add native tests for registration identity, duplicate rejection, factory creation, palette participation behavior, and catalog version bumps | FX-04, FX-05 | Native tests fail on duplicate ids, broken instance creation, or missing version/census updates |

## Phase B - Module Contribution Path and Default-Built Effect Packs

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-07 | done | Define the `effects.*` module contribution contract for boot-time registration and stable source-module ownership | FX-04, FX-05 | Effect modules register their catalog slice through one shared `EffectManager` API during boot without bypassing module lifecycle rules |
| FX-08 | done | Scaffold the default-built first-party `effects.core` module under `src/modules/` for the baseline effect catalog | FX-07 | The repo contains a first-party `effects.core` module that is compiled by default and clearly owns the shipped baseline catalog slice |
| FX-09 | done | Add effect-registration tags and collapse the planned first-party effect families into `effects.core` | FX-08 | The shipped first-party catalog lives in `effects.core`, and effect registrations expose comma-separated tags that the UI can use to organize motion, sparkle, atmosphere, and related families without extra built-in modules |
| FX-10 | todo | Add module-manager integration tests covering effect registration during configure/setup and stable module ordering | FX-05, FX-07, FX-09 | Default-built effect modules register predictably and produce one merged effect catalog at boot |

## Phase C - Render Integration and Assignment Model

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-11 | done | Refactor `RenderPipeline` to resolve effects by registration identity rather than only by injected pointer | FX-04 | Segments can bind an effect by stable id while still allowing direct test injection where needed |
| FX-12 | done | Add runtime effect assignment DTOs that separate registration id, parameter values, live instance state, and source module identity | FX-02, FX-11 | Effect selection and parameter updates can be represented without exposing concrete C++ types |
| FX-13 | done | Implement safe fallback/rebind behavior for missing or invalid effect ids | FX-09, FX-11, FX-12 | Runtime always falls back to a stable default-built effect instead of leaving a segment unrendered |
| FX-14 | done | Add parameter application and validation flow for per-segment effect instances | FX-02, FX-12 | Invalid parameter payloads fail cleanly and valid payloads produce deterministic live instance updates |
| FX-15 | done | Add native tests for effect assignment, parameter validation, fallback, and instance reset-on-switch behavior | FX-11, FX-13, FX-14 | Tests cover switching between effects, resizing, invalid ids, and fallback when configured effect ids are unavailable |

## Phase D - Default-Built Core Effect Module

Goal: land the smallest credible first-party effect module that proves the registry, parameter model, palette contract, and module-owned catalog contribution path.

Target first-wave effects to clone from WLED:

- `Fill` semantics via the existing fallback/default fill path, with solid-versus-gradient appearance determined by palette choice plus optional `phase_time_ms`, `travel_time_ms`, `edge_softness`, `background_mode`, `wrap_mode`, and `blend_mode`
- `Blink`
- `Breathe`
- `Fade`
- `Wipe`
- `Sweep`
- `Colorloop`

Rainbow-style multiband color fields should no longer be planned as standalone effects in this backlog. They belong on the palette side through palette generators, remappers, or other palette-driven sampling strategies.

### Phase D First-Wave Registration Descriptor Plan

The first shipped `effects.core` registrations should use a small, stable descriptor surface that proves the catalog model without carrying forward WLED's slider naming.

#### fallback/default fill or one catalog `fill` entry

| Parameter id | Display name | Type | Intent |
|---|---|---|---|
| `phase_time_ms` | Phase Time | integer milliseconds | Controls the duration of one palette-offset motion cycle when the fill field scrolls without changing its overall composition model. Lower values scroll faster. |
| `travel_time_ms` | Travel Time | integer milliseconds | Controls the duration of one travelling transition or seam motion cycle when the fill family is used in a gradient-like presentation. Lower values move faster. |
| `edge_softness` | Edge Softness | float or integer percent | Controls whether the fill family presents a hard boundary or a soft blend region. |
| `background_mode` | Background Mode | enum | Controls how the non-dominant portion of the fill is composed when the family is used as a travelling transition rather than a full-field sample. Use the shared palette-derived background enum rather than anchored accent semantics. One fill registration backed by `DefaultEffect` semantics plus these optional controls is enough; a solid look should come from selecting a solid palette, not from adding separate `solid`, `palette`, or `gradient` ids. |
| `wrap_mode` | Wrap Mode | enum | Controls how palette-space sampling behaves when fill offsets move beyond palette bounds. Match the runtime sampling options rather than relying on implicit library defaults. |
| `blend_mode` | Blend Mode | enum | Controls how adjacent palette stops are interpolated for fill sampling. Match the runtime sampling options exposed by the palette layer. |

#### `blink`

Shared core: `blink_gate`

| Parameter id | Display name | Type | Intent |
|---|---|---|---|
| `cycle_time_ms` | Cycle Time | integer milliseconds | Controls the duration of one gate cycle. Lower values repeat faster. |
| `lit_fraction` | Lit Fraction | float or integer percent | Controls how long the foreground stays active during each cycle. Lower values should cover strobe-like behavior without requiring a separate `strobe` registration. |
| `background_mode` | Background Mode | enum | Use the same shared palette-derived background enum as fill. A two-tone look must come from palette-derived roles, not a separate secondary-color slot or a public mode switch. |

#### `breathe`, `fade`

Shared core: `pulse_mix`

| Parameter id | Display name | Type | Intent |
|---|---|---|---|
| `cycle_time_ms` | Cycle Time | integer milliseconds | Controls the duration of one pulse cycle. Lower values pulse faster. |
| `blend_amount` | Blend Amount | float or integer percent | Controls how strongly the palette-sampled foreground overtakes the background color. |
| `background_mode` | Background Mode | enum | Usually `palette_fill`, potentially with `background_level` or a locked accent anchor if the family needs contrast. |
| `waveform` | Waveform | enum | `eased_breathe`, `triangle`, or `sine`. The `breathe` registration should lock the eased envelope; `fade` should default to a symmetric pulse. |

#### `wipe`, `sweep`, `wipe_random`, `sweep_random`

Shared core: `wipe_travel`

| Parameter id | Display name | Type | Intent |
|---|---|---|---|
| `travel_time_ms` | Travel Time | integer milliseconds | Controls the duration of one boundary travel path. Lower values move faster. |
| `edge_softness` | Edge Softness | float or integer percent | Controls whether the boundary is hard or blended. |
| `background_mode` | Background Mode | enum | Usually `off` or `palette_fill`, depending on whether the family wipes into black or over an existing palette field. |
| `mirror_mode` | Mirror Mode | enum | `one_way_reset` for wipe, `bounce_refill` for sweep. |

#### `colorloop`

Shared core: `hue_fill_cycle`

| Parameter id | Display name | Type | Intent |
|---|---|---|---|
| `phase_time_ms` | Phase Time | integer milliseconds | Controls the duration of one hue rotation cycle. Lower values rotate faster. |
| `blend_amount` | Color Richness | float or integer percent | Controls the amount of white mix or desaturation. Do not label this `saturation` in PicoLED even though WLED does. If the first implementation is still hue-wheel based, treat palette-remapping or palette-generator work as a follow-on requirement rather than disabling palette selection. |

Descriptor-shaping guidance for Phase D:

- Prefer `EffectParameterValueType::Enum` for `background_mode`, `mirror_mode`, and `waveform`.
- Prefer hiding or locking parameters per registration over exposing WLED variant flags directly.
- Keep the first-wave registrations small; prove naming consistency before adding exact-count controls or secondary modulation parameters.
- If implementation pressure forces one extra control, prefer one that exposes a visible family behavior such as `edge_softness` or `lit_fraction`, not a WLED compatibility artifact.

### Concrete `effects.core` Descriptor Baseline

Use the current runtime `EffectRegistration` surface directly when shaping the initial `effects.core` catalog, but do not treat palette behavior as a separate user-facing metadata block in the registration sketches below.

Descriptor constraints for the current runtime DTO:

- `EffectRegistration` does not yet support hidden, locked, or preset-only parameters.
- When a family needs a fixed preset such as `breathe.waveform=eased_breathe`, model that as a separate registration only when the preset must stay hidden. Shared motion families such as `wipe` and `sweep` can expose `mirror_mode` directly when the UI should be free to retune them.
- Use `radio` for enum parameters with 2 or 3 options and `select` for enum parameters with 4 or more options.
- Keep the stable fallback registration id at `effects.core.default` for now. The descriptor surface below treats it as the user-facing fill family shape so the fallback path and the catalog-backed fill path stay aligned.

First-pass numeric conventions for `effects.core` descriptors:

- Temporal timing parameters use `valueType=integer`, `controlType=numeric` or `slider`, and a millisecond range such as `minValue=0`, `maxValue=10000`, with `0` reserved for disabled or static behavior where that family supports it.
- Segment-relative widths, fractions, blends, and decay amounts use `valueType=float`, `controlType=slider`, and normalized `0.0..1.0` ranges.
- Small discrete counts use `valueType=integer`, `controlType=slider`, and compact ranges such as `1..16`.

Initial enum option sets for `effects.core`:

| Parameter id | Control type | Options |
|---|---|---|
| `background_mode` | `radio` or `select` depending on subset size | `off` (`Off`), `palette_fill` (`Palette Fill`), `palette_accent` (`Palette Accent`) |
| `wrap_mode` | `select` | `clamp` (`Clamp`), `circular` (`Circular`), `mirror` (`Mirror`), `hold_first` (`Hold First`), `hold_last` (`Hold Last`), `blackout` (`Blackout`) |
| `blend_mode` | `select` | `linear` (`Linear`), `nearest` (`Nearest`), `step` (`Step`), `hold_midpoint` (`Hold Midpoint`), `smoothstep` (`Smoothstep`), `cubic` (`Cubic`), `cosine` (`Cosine`), `gamma_linear` (`Gamma Linear`), `dithered_linear` (`Dithered Linear`) |
| `mirror_mode` | `radio` or `select` depending on subset size | `single` (`Single`), `dual_opposed` (`Dual Opposed`), `bounce_reflect` (`Bounce Reflect`), `one_way_reset` (`One-Way Reset`), `bounce_refill` (`Bounce Refill`) |
| `waveform` | `radio` or `select` depending on subset size | `sine` (`Sine`), `triangle` (`Triangle`), `saw` (`Saw`), `pulse` (`Pulse`), `eased_breathe` (`Eased Breathe`) |
| `smoothing` | `radio` | `stepped` (`Stepped`), `smoothed` (`Smoothed`) |

Concrete Phase D registration shapes for `effects.core`:

| Registration id | Display name | Tags | Public parameter descriptors |
|---|---|---|---|
| `effects.core.default` | `Fill` - full-segment palette field with optional scroll or travelling seam | `core,default,fallback,fill` | `phase_time_ms`: integer/numeric, initial `0`, range `0..10000`, unit `ms`; `travel_time_ms`: integer/numeric, initial `0`, range `0..10000`, unit `ms`; `edge_softness`: float/slider, initial `0.15`, range `0.0..1.0`; `background_mode`: enum/radio, initial `fill`, options `black`, `white`, `fill`, `fill_complimentary`, `brightest`, `darkest`, `average`, `brightest_complimentary`, `darkest_complimentary`, `average_complimentary`; `wrap_mode`: enum/select, initial `circular`, options `clamp`, `circular`, `mirror`, `hold_first`, `hold_last`, `blackout`; `blend_mode`: enum/select, initial `linear`, options `linear`, `nearest`, `step`, `hold_midpoint`, `smoothstep`, `cubic`, `cosine`, `gamma_linear`, `dithered_linear` |
| `effects.core.intensity-in-time-overlay` | `Intensity In Time Overlay` - frame-wide waveform filter applied after the source stage | `core,overlay,intensity,time,waveform` | `cycle_time_ms`: integer/numeric, initial `1000`, range `0..10000`, unit `ms`; `phase_offset_fraction`: float/slider, initial `0.0`, range `0.0..1.0`; `phase_skew`: float/slider, initial `0.5`, range `0.0..1.0`; `minimum_level`: float/slider, initial `0.0`, range `0.0..1.0`; `maximum_level`: float/slider, initial `1.0`, range `0.0..1.0`; `waveform`: enum/select, initial `sine`, options `sine`, `triangle`, `saw`, `pulse`, `eased_breathe`; `background_mode`: enum/radio, initial `black`, options `black`, `white`, `fill`, `fill_complimentary`, `brightest`, `darkest`, `average`, `brightest_complimentary`, `darkest_complimentary`, `average_complimentary` |
| `effects.core.wipe` | `Wipe` - transition fill preset with a one-way travelling boundary | `core,motion,transition,wipe` | `travel_time_ms`: integer/numeric, initial `1000`, range `0..10000`, unit `ms`; `edge_softness`: float/slider, initial `0.0`, range `0.0..1.0`; `background_mode`: enum/radio, initial `black`, options `black`, `white`, `fill`, `fill_complimentary`, `brightest`, `darkest`, `average`, `brightest_complimentary`, `darkest_complimentary`, `average_complimentary`; `mirror_mode`: enum/radio, initial `one_way_reset`, options `one_way_reset`, `bounce_refill` |
| `effects.core.sweep` | `Sweep` - transition fill preset with bounce-refill motion defaults | `core,motion,transition,sweep` | `travel_time_ms`: integer/numeric, initial `1000`, range `0..10000`, unit `ms`; `edge_softness`: float/slider, initial `0.10`, range `0.0..1.0`; `background_mode`: enum/radio, initial `fill`, options `black`, `white`, `fill`, `fill_complimentary`, `brightest`, `darkest`, `average`, `brightest_complimentary`, `darkest_complimentary`, `average_complimentary`; `mirror_mode`: enum/radio, initial `bounce_refill`, options `one_way_reset`, `bounce_refill` |
| `effects.core.colorloop` | `Colorloop` - full-field color cycling through palette or hue phase | `core,color,cycle` | `phase_time_ms`: integer/numeric, initial `1000`, range `0..10000`, unit `ms`; `blend_amount`: float/slider, initial `1.0`, range `0.0..1.0`, label `Color Richness` |
| `effects.core.intensity-in-space-overlay` | `Intensity In Space Overlay` - segment-space waveform filter that can optionally scroll over time | `core,overlay,intensity,space,waveform` | `phase_time_ms`: integer/numeric, initial `0`, range `0..10000`, unit `ms`; `phase_offset_fraction`: float/slider, initial `0.0`, range `0.0..1.0`; `phase_skew`: float/slider, initial `0.5`, range `0.0..1.0`; `minimum_level`: float/slider, initial `0.20`, range `0.0..1.0`; `maximum_level`: float/slider, initial `1.0`, range `0.0..1.0`; `waveform`: enum/select, initial `sine`, options `sine`, `triangle`, `saw`, `pulse`, `eased_breathe`; `background_mode`: enum/radio, initial `black`, options `black`, `white`, `fill`, `fill_complimentary`, `brightest`, `darkest`, `average`, `brightest_complimentary`, `darkest_complimentary`, `average_complimentary` |

### Phase E Motion And Sparkle Descriptor Proposal

These families are the next point where palette-role vocabulary needs to stay explicit rather than falling back into WLED-style implicit color slots.

| Registration | Shared core | Proposed parameters | Palette-role defaults | Notes |
|---|---|---|---|---|
| `scan` | `scan_bounce` | `travel_time_ms`, `band_width`, `mirror_mode`, `background_mode` | Active band should default to a fixed `palette_accent` role; background should usually be `off` or `palette_fill` | `Scan Dual` should lock `mirror_mode=dual_opposed`; only add `foreground_anchor` later if one accent sample is not enough |
| `theater` | `theater_crawl` | `travel_time_ms`, `band_width`, `gap_width`, `background_mode` | Lit windows should default to a fixed `palette_accent` role; gaps should default to `off` or `palette_fill` | Rainbow variants should be presets until locked or hidden parameters exist; non-rainbow forms should remain palette-derived |
| `running` | `running_wave` | `travel_time_ms`, `field_scale`, `waveform`, `mirror_mode`, `background_mode` | The moving waveform should default to direct palette sampling; background should usually be `palette_fill` | `Saw` should be a locked `waveform=saw` preset; mirrored forms should come from `mirror_mode` |
| `chase` | `chase_runner` | `travel_time_ms`, `band_width`, `segment_count`, `background_mode` | Chase heads should default to a fixed `palette_accent` role; background should usually be `off` or `palette_fill` | Random and rainbow forms should remain presets until locked or hidden procedural color-mode parameters exist; multi-band forms should come from `segment_count` |
| `scanner` | `scanner_trail` | `travel_time_ms`, `trail_decay`, `mirror_mode`, `background_mode` | Scanner head should default to a fixed `palette_accent` role; retained trail/background should default to `off` or a low-level `palette_fill` | `Lighthouse` should be a preset over the same family; add `background_level` only if retained fill needs separate intensity control |
| `sinelon` | `sinelon_trail` | `travel_time_ms`, `trail_decay`, `mirror_mode`, `density` | Moving heads should default to a fixed `palette_accent` role; no persistent background is required by default | Dual and juggle-like forms should come from `mirror_mode` and `density`; rainbow forms should remain presets until hidden parameter support exists |
| `sparkle_overlay` | `sparkle_overlay` | `spawn_time_ms`, `density`, `background_mode`, `background_level` | Background should default to `palette_fill`; sparkles should default to a fixed `palette_accent` role | This family should be surfaced through overlay assignment, not as an explicit base-effect registration. `Glitter`, `Solid Glitter`, and random-per-event variants should remain overlay presets; a solid-looking preset should come from a single-color palette, not a separate solid-color state |
| `twinkle` | `twinkle_decay` | `spawn_time_ms`, `trail_decay`, `density`, `background_mode` | Twinkles should default to a fixed `palette_accent` role; background should default to `off` or `palette_fill` | `Colortwinkles` should differ by palette-role or random-event policy, not by a new engine |
| `twinklefox` | `twinklefox_family` | `twinkle_time_ms`, `density`, `smoothing`, `background_mode` | Twinkle envelopes should default to a fixed `palette_accent` role; background should default to `palette_fill` | Reverse or sharper-envelope forms should come from presets; if a second stable role is needed, use `background_anchor` rather than fixed secondary color semantics |

### Phase E Concrete `effects.core` Descriptor Shapes

Concrete Phase E registration shapes for `effects.core` should stay parameterized unless a preset cannot be represented cleanly without hidden or locked values.

Sparkle/glitter is intentionally excluded from the base-effect registration table below. It should be represented through an overlay-assignment catalog or equivalent overlay descriptor surface rather than a standalone `effects.core` effect id.

| Registration id | Display name | Tags | Public parameter descriptors |
|---|---|---|---|
| `effects.core.scan` | `Scan` - bouncing or mirrored active band over a background field | `core,motion,scan` | Fixed palette-role preset: active band samples `palette_accent`; `travel_time_ms`: integer/numeric, initial `1000`, range `0..10000`, unit `ms`; `band_width`: float/slider, initial `0.12`, range `0.02..0.50`; `mirror_mode`: enum/radio, initial `single`, options `single`, `dual_opposed`; `background_mode`: enum/radio, initial `off`, options `off`, `palette_fill` |
| `effects.core.theater` | `Theater` - repeating lit windows that crawl across the segment | `core,motion,theater,pattern` | Fixed palette-role preset: lit windows sample `palette_accent`; `travel_time_ms`: integer/numeric, initial `1000`, range `0..10000`, unit `ms`; `band_width`: float/slider, initial `0.10`, range `0.02..0.30`; `gap_width`: float/slider, initial `0.20`, range `0.02..0.50`; `background_mode`: enum/radio, initial `off`, options `off`, `palette_fill` |
| `effects.core.running` | `Running` - repeated wave pattern travelling through the palette field | `core,motion,wave` | `travel_time_ms`: integer/numeric, initial `1000`, range `0..10000`, unit `ms`; `field_scale`: integer/slider, initial `4`, range `1..16`; `waveform`: enum/select, initial `sine`, options `sine`, `triangle`, `saw`; `mirror_mode`: enum/radio, initial `single`, options `single`, `dual_opposed`; `background_mode`: enum/radio, initial `palette_fill`, options `off`, `palette_fill` |
| `effects.core.chase` | `Chase` - one or more lit heads pursuing each other along the segment | `core,motion,chase` | Fixed palette-role preset: chase heads sample `palette_accent`; `travel_time_ms`: integer/numeric, initial `850`, range `0..10000`, unit `ms`; `band_width`: float/slider, initial `0.08`, range `0.02..0.25`; `segment_count`: integer/slider, initial `4`, range `1..16`; `background_mode`: enum/radio, initial `off`, options `off`, `palette_fill` |
| `effects.core.scanner` | `Scanner` - moving head with a fading trail behind it | `core,motion,scanner,trail` | Fixed palette-role preset: scanner head samples `palette_accent`; `travel_time_ms`: integer/numeric, initial `850`, range `0..10000`, unit `ms`; `trail_decay`: float/slider, initial `0.70`, range `0.05..1.0`; `mirror_mode`: enum/radio, initial `single`, options `single`, `dual_opposed`; `background_mode`: enum/radio, initial `off`, options `off`, `palette_fill` |
| `effects.core.sinelon` | `Sinelon` - smooth moving head with persistent fading motion trails | `core,motion,trail,sinelon` | Fixed palette-role preset: moving heads sample `palette_accent`; `travel_time_ms`: integer/numeric, initial `850`, range `0..10000`, unit `ms`; `trail_decay`: float/slider, initial `0.75`, range `0.05..1.0`; `mirror_mode`: enum/radio, initial `single`, options `single`, `dual_opposed`; `density`: float/slider, initial `0.15`, range `0.05..1.0` |
| `effects.core.twinkle` | `Twinkle` - independent light-up events that fade back into the background | `core,twinkle,sparkle` | Fixed palette-role preset: twinkles sample `palette_accent`; `spawn_time_ms`: integer/numeric, initial `140`, range `0..10000`, unit `ms`; `trail_decay`: float/slider, initial `0.65`, range `0.05..1.0`; `density`: float/slider, initial `0.20`, range `0.05..1.0`; `background_mode`: enum/radio, initial `off`, options `off`, `palette_fill` |
| `effects.core.twinklefox` | `Twinklefox` - richer twinkle envelopes with smoother showcase-style fading | `core,twinkle,showcase` | Fixed palette-role preset: twinkle envelopes sample `palette_accent`; `twinkle_time_ms`: integer/numeric, initial `900`, range `0..10000`, unit `ms`; `density`: float/slider, initial `0.25`, range `0.05..1.0`; `smoothing`: enum/radio, initial `smoothed`, options `stepped`, `smoothed`; `background_mode`: enum/radio, initial `palette_fill`, options `off`, `palette_fill` |

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-16 | done | Create the default-built `effects.core` module and move the current fallback/default effect into its catalog shape | FX-09, FX-13 | The fallback effect is contributed by a real first-party effect module instead of a special render-only path |
| FX-17 | todo | Implement parameterized `Blink` and `Breathe` in `effects.core`, and keep fill semantics collapsed into the existing default/fill path | FX-14, FX-16 | `Blink` and `Breathe` register cleanly through the module path, `Blink Rainbow` and `Strobe`-like behavior are achieved through parameters or presets rather than duplicate ids, and the baseline fill semantics remain deterministic and catalog-backed |
| FX-18 | todo | Implement `Fade`, `Wipe`, and `Sweep` with consistent motion math and palette handling | FX-17 | Core transition effects share reusable timing/color interpolation seams where appropriate |
| FX-19 | todo | Implement `Colorloop` and the parameterized `fill` family behaviors in `effects.core`, and route rainbow-style multiband work to palette-side follow-ons | FX-18 | `Colorloop` exercises hue motion, the parameterized fill family reuses `DefaultEffect` as the zero-motion baseline without duplicate `palette`, `solid`, or `gradient` registrations, and rainbow-like multiband presentation is tracked as palette-generator or palette-remap work rather than a standalone effect |
| FX-20 | todo | Add native golden tests for core-module frame evolution, resize behavior, and catalog registration | FX-17, FX-18, FX-19 | Frame-to-frame output for the core module is deterministic and boot registration is test-covered |

## Phase E - Core Module Motion and Sparkle Families

Goal: cover the common WLED-style moving and twinkle effects that users expect first on strips.

Target family wave:

- parameterized `scan`
- parameterized `theater`
- parameterized `running`
- parameterized `chase`
- parameterized `scanner`
- parameterized `sinelon`
- parameterized sparkle/glitter overlay family through overlay assignment, not a standalone effect registration
- parameterized `twinkle`
- parameterized `twinklefox`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-21 | todo | Implement reusable motion primitives for dot travel, bidirectional bounce, and trail decay | FX-19 | Scanner/chase/sinelon-style effects share common math instead of reimplementing position logic repeatedly |
| FX-22 | todo | Define registration-tag conventions inside `effects.core` for scan/chase/scanner/sinelon-style families | FX-09, FX-21 | Motion-oriented effects in `effects.core` share stable UI tags and helper seams instead of being split into a separate built-in module |
| FX-23 | todo | Implement the motion-focused parameterized families in `effects.core` (`scan`, `theater`, `running`, `chase`, `scanner`, and `sinelon`) | FX-22 | The moving-dot and chase families register with stable ids, typed params, documented palette interaction behavior, and consistent family tags without duplicating WLED preset names as separate ids |
| FX-24 | todo | Define registration-tag conventions inside `effects.core` for twinkle families and define overlay-tag conventions for sparkle/glitter overlay families | FX-09, FX-21 | Twinkle effects keep stable family tags inside `effects.core`, while sparkle/glitter overlay behavior gets a parallel overlay taxonomy instead of being forced into a standalone effect registration |
| FX-25 | todo | Implement the sparkle/glitter overlay family plus the parameterized twinkle families | FX-24 | Randomized sparkle/glitter overlay behavior and twinkle families use per-instance RNG/state, deterministic test seeds, and consistent tag taxonomy without duplicating preset names as separate ids |
| FX-26 | todo | Add native tests for motion-path correctness, twinkle density, seeded randomness, trail decay, and tag-based catalog census | FX-23, FX-25 | Motion and sparkle effects are validated without depending on visual/manual inspection |

## Phase F - Core Module Atmosphere and Showcase Families

Goal: add the more recognizable WLED-style signature effects that exercise richer state, palette sampling, and simulation-lite behavior.

Target family wave:

- parameterized warm-flicker family
- `Fire 2012`
- `Aurora`
- `Pacifica`
- parameterized ripple/wave family, with `Lake` only separate if visually necessary
- `Colorwaves`
- `Plasma`
- parameterized `noise` family
- parameterized `meteor` family
- parameterized burst family
- parameterized ballistic-dots family
- `Two Dots`
- `Halloween Eyes`
- `Lightning`
- `Percent`
- `Sunrise`
- `TV Simulator`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-27 | todo | Implement reusable simulation helpers for heat maps, ripple waves, ballistic dots, and seeded noise | FX-21 | Stateful atmospheric effects build on shared helpers rather than custom per-effect containers only |
| FX-28 | todo | Define registration-tag conventions inside `effects.core` for fire, noise, water, and atmospheric families | FX-09, FX-27 | Atmospheric effects in `effects.core` share documented tags and shared simulation helpers instead of a separate built-in module boundary |
| FX-29 | todo | Implement the atmosphere family wave in `effects.core` | FX-28 | Heat, noise, and ocean-style families run with per-instance state, documented parameter schemas, and consistent family tags without duplicating preset names as separate ids |
| FX-30 | todo | Implement the showcase and simulation-lite family wave in `effects.core` | FX-27, FX-29 | Recognizable WLED-style behaviors are available with PicoLED-native parameter descriptors, fallback behavior, and consistent family tags while shared families stay parameterized rather than expanding into duplicate ids |
| FX-31 | todo | Add native tests for seeded simulation effects, palette sampling invariants, long-run state stability, and tag-based registration counts | FX-29, FX-30 | Tests catch state corruption, unbounded growth, and non-deterministic output regressions |

## Phase G - Control Contracts and Discovery Surfaces

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-32 | todo | Define CQRS read models for effect catalog listing, effect detail, active segment effect state, and source module metadata | FX-04, FX-12 | Runtime can project effect metadata, active assignment state, and owning module identity without exposing internal class details |
| FX-33 | todo | Implement metadata serialization contract for `/api/effects` parity | FX-02, FX-32 | Effect ids, display names, parameter descriptors, palette participation semantics, owning module, and versioned schema fields serialize consistently |
| FX-34 | todo | Add serial-first control commands/queries for effect assignment and parameter updates | FX-14, FX-32 | Serial adapter can list effects, assign one by id, and update params using the shared CQRS contracts |

REST/web effect follow-on items `FX-35` and `FX-36` now live in [01-network-http-web-backlog.md](01-network-http-web-backlog.md).

## Phase H - Missing-Effect Recovery and Completion Gates

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-37 | todo | Implement fallback behavior for missing or unavailable module-provided effects | FX-13, FX-07 | If a configured effect id is absent from the boot-registered catalog, runtime rebinds the segment to a stable fallback without crashes |
| FX-38 | todo | Add diagnostics/log events for effect registration failures, invalid assignments, module registration deltas, and runtime render faults | FX-04, FX-14, FX-37 | Effect subsystem failures and module-driven catalog changes are observable with stable event shapes and actionable reasons |
| FX-39 | todo | Add native and smoke coverage for boot registration, catalog listing, effect switching, unavailable-effect fallback, and end-to-end render/show flows | FX-33, FX-34, FX-38 | Tests cover boot-to-render scenarios using the default-built `effects.core` catalog and fallback cases |
| FX-40 | todo | Complete execution-backlog item `P2-08` with this subsystem | FX-20, FX-33, FX-34 | Runtime exposes a stable effect catalog and parameter schema contract with parity to actual effect bindings |
| FX-41 | todo | Complete execution-backlog item `P2-09` for effects once missing-effect fallback behavior exists | FX-37, FX-40 | Configured module-provided effect ids that are unavailable in the active firmware image resolve safely without leaving invalid live bindings |
| FX-42 | todo | Feed the baseline module wave item `P5-03` with the shipped `effects.core` catalog from this backlog | FX-22, FX-24, FX-28, FX-40 | The baseline module wave includes a healthy default-built effect module and tag-organized catalog instead of a one-off built-in effect registry |

## Phase I - Multi-Effect Segment Composition

Design reference: [../plan/architecture/A4-segment-multi-effect-composition.md](../plan/architecture/A4-segment-multi-effect-composition.md).

Goal: replace the fixed `base effect + optional overlay` segment model with an ordered effect-stage list addressed by index, so execution order is explicit and supports one source stage plus multiple filter stages in the first rollout.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-43 | todo | Replace fixed base-plus-overlay assignment DTOs and persisted render-state fields with an ordered index-addressed `effectStages[]` model plus legacy migration | FX-14 | Legacy configs with `effectId` and `overlayId` normalize into canonical ordered stage lists without manual repair |
| FX-44 | todo | Extend `EffectRegistration` metadata with `Source` vs `Filter` stage semantics and validate stage ordering on the Core 0 write path | FX-43 | Invalid chains such as filter-only or post-filter source insertion are rejected before persistence |
| FX-45 | todo | Refactor `ConfiguredRenderStateStore`, diff classification, and `RenderingManager` planning around stage-list changes instead of fixed effect and overlay slots | FX-43, FX-44 | Stage additions, removals, reorder, and parameter edits produce stable normalized configured state and one coherent change classification path |
| FX-46 | todo | Replace slot-specific render commands with one atomic per-segment effect-pipeline update handoff | FX-45 | Core 1 receives full normalized stage-list updates rather than separate base and overlay commands |
| FX-47 | todo | Refactor `RenderPipeline` runtime segment state from `instance + overlayInstance` to ordered stage runtime and sequential execution | FX-44, FX-46 | A segment can execute `source + filter + filter` deterministically, with next-frame cadence derived from the active stage set |
| FX-48 | todo | Add canonical CQRS contracts and read models for index-addressed stage-list assignment, while keeping temporary shims for legacy `effect.set` and `overlay.set` commands | FX-45, FX-46 | Adapters can read and write the full ordered stage list using explicit stage indexes, and legacy callers continue to work during migration |
| FX-49 | todo | Add native coverage for schema migration, stage validation, runtime execution order, fallback behavior, and diagnostics | FX-47, FX-48 | CI fails if a regression reintroduces the hard two-slot assumption or breaks legacy migration |
| FX-50 | todo | Rebase overlay-family follow-on work onto the stage-list pipeline and remove remaining fixed-overlay assumptions from effect taxonomy and docs | FX-47, FX-48 | Sparkle/glitter and future filter families expand through the stage-list model instead of requiring another schema change |

## Recommended Execution Order

1. Land the kernel-owned `EffectManager` and module contribution contract before implementing more concrete effects.
2. Scaffold the default-built `effects.core` module early so the shipped first-party catalog uses the same lifecycle as future extension modules.
3. Use `effects.core` to prove the catalog, parameter model, and tag taxonomy with simple effects first.
4. Land the multi-effect stage-list model before expanding overlay-family work beyond the current single optional overlay slot.
5. Add shared motion and simulation helpers before cloning the larger WLED families.
6. Do not start the extracted HTTP/web effect work until runtime registration ids, source-module metadata, parameter schemas, and the canonical stage-list shape are stable.
7. Keep audio-reactive, 2D, image, and particle-heavy effects deferred until the 1D default-built module wave is complete and well-tested.

## Deferred Scope

The following effect families are intentionally deferred out of this backlog's initial execution path:

- WLED 1D audio-reactive effects (`Pixels`, `Freqwave`, `Waterfall`, and related FFT-driven modes)
- WLED 2D effects (`Matrix`, `Game Of Life`, `Polar Lights`, and related matrix-only modes)
- WLED particle-system families (`PS Volcano`, `PS Fireworks`, `PS GEQ`, and related variants)
- Image/GIF-style or asset-backed effects
- Multi-source blended transitions between two live generator layers

These can become follow-on backlogs once the 1D non-audio effect catalog and metadata contracts are complete.

## Dependencies on Existing Backlog

- `P2-08` is the execution slice that this backlog expands in detail and should be treated as complete only when `FX-32` through `FX-40` are done.
- `P2-09` depends on `FX-37` because unavailable-effect fallback behavior must use the same safety rules as palette fallback.
- `P5-03` should consume the results of `FX-22`, `FX-24`, `FX-28`, and `FX-42` for the shipped `effects.core` catalog wave rather than introducing a second registration model.
- `PAL-20` and `PAL-21` are already the palette-side prerequisites for palette-aware effects and should be reused rather than bypassed.
- Effect web/UI follow-on items now live in [01-network-http-web-backlog.md](01-network-http-web-backlog.md).

## Exit Criteria

This backlog is complete when:

- The runtime has a real kernel-owned `EffectManager` with stable registration ids, instance factories, and module-aware catalog versioning.
- First-party default-built effects are contributed through `effects.core` and any future optional `effects.*` extension modules, not ad hoc hard-coded bootstrap paths.
- The first-wave and second-wave 1D non-audio WLED clone set is available through default-built effect modules with PicoLED-native parameter descriptors.
- Render assignment, fallback, and palette interaction behavior are deterministic and covered by native tests.
- Serial-first control surfaces can enumerate effects and assign/update them through shared contracts.
- Configured effect ids that are unavailable in the active firmware image resolve safely to a stable fallback.
- `/api/effects` metadata parity is ready for the later web/UI track.