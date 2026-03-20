# Native Render Simulator Matrix

This matrix is a curated set of suggested simulator runs for visual regression work, palette audits, and effect-behavior comparisons.

The intent is not to prescribe one canonical parameter set for every effect. The goal is to cover the combinations that are most likely to reveal palette sampling problems, phase progression bugs, waveform mapping issues, and overlay-composition regressions.

Use these suggestions with the simulator contract documented in `docs/usage/native-render-simulator.md`.

## Baseline Defaults

Unless a row says otherwise, use these defaults:

- `pixelCount`: `16`
- `durationMs`: `320`
- `outputFormat`: `RGB8`
- base frame tick schedule: whatever the effect chain returns naturally
- `scale_palette`: `true`
- `palette_step`: `1`
- overlay `minimum_level`: `0.0`
- overlay `maximum_level`: `1.0`
- overlay `background_mode`: `black`

Timing references from the current effect implementations (increment-per-tick model):

- `FillEffect::DefaultPhaseRate`: `218` (≈ 10-second palette cycle at 30 FPS)
- `ColorLoopEffect::DefaultPhaseRate`: `218`
- `IntensityInSpaceOverlay::DefaultPhaseRate`: `218`
- `IntensityInTimeOverlay::DefaultCycleRate`: `218`
- default schedule hint for these effects is rate-derived; for the default `218` rate it is `6 ticks` (`max(1, 218 / 32)`)
- rate semantics: `scroll_rate`, `drift_rate`, and `cycle_rate` are U16 phase increments per pipeline tick; one full cycle takes `65536 / rate` ticks. Higher value = faster.
- `scroll_rate` drives palette-scroll phase in `FillEffect` and `ColorLoopEffect`; useful range `0–3000`.
- `drift_rate` drives waveform-drift phase in `IntensityInSpaceOverlay`; useful range `0–500`.
- `churn_rate` drives sparkle bucket advancement in `SparkleOverlay`; useful range `0–100`.
- calibration: `rate ≈ 218` → 10-second cycle; `rate ≈ 2185` → 1-second cycle at 30 FPS
- fractional rate support: all `_rate` parameters accept float values; sub-1 values produce sub-integer advance schedules where the phase moves one unit every `⌈32 / (rate × 32)⌉ = ⌈1/rate⌉` ticks; `scroll_rate=0.5` completes a full cycle in ~131,072 ticks (roughly 72 minutes at 30 FPS); fractional rates are useful when even the integer minimum `rate=1` moves too fast for a desired ambient effect
- `durationMs` in simulator JSON is a raw tick count equivalent to `durationTicks`; there is no ms-to-ticks conversion inside the simulator; `durationMs=60000` runs exactly 60,000 render ticks
- spec file rate calibration: checked-in spec files use `scroll_rate=4`, `drift_rate=4`, and `cycle_rate=4` rather than the firmware default of 218 so that 15,000-tick runs contain roughly 3–4 complete animation cycles for visual inspection; the `colorloop-overlay` runs intentionally retain `drift_rate=1` / `cycle_rate=1` (one near-complete sweep in 15,000 ticks) because those runs are specifically for waveform-shape inspection

Recommended waveform sweep set for overlay-focused runs:

- `sine`
- `triangle`
- `saw`
- `pulse`
- `eased_breathe`

## Minimum Runtime Rules

Use these rules when picking `durationMs` for a run:

- Static spatial inspections with `scroll_rate=0` (fill/colorloop) or `drift_rate=0` (space overlay) only need `48 ms` to capture three frames and prove the output is stable.
- Animated runs have two different coverage targets:
	- cycle coverage: enough time to see one full configured motion cycle and one extra frame
	- domain coverage: enough time, and a fine enough frame tick schedule, to observe the palette or waveform domain at meaningful resolution
- For palette-driven source effects such as `Fill` and `ColorLoop`, `scroll_rate` is the U16 phase increment added per pipeline tick. One full palette cycle completes in `65536 / scroll_rate` ticks.
- With the current build configuration, `LW_PALETTE_DOMAIN_MAX_INDEX=1023`, so one full palette sweep spans `1024` domain positions; each domain stop covers `64` U16 phase units (`65536 / 1024`).
- At the default `6`-tick schedule hint for `FillEffect`, stop-by-stop palette-domain coverage requires at least `1024 * 6 = 6144` simulated ticks when you want one domain sample opportunity per rendered frame.
- If `scroll_rate` is greater than `64`, the effect advances more than one palette stop per frame and will skip domain positions; the cycle still completes, but not every stop is sampled.
- For single-domain animated first-pass coverage, use at least the larger of:
	- one full configured cycle plus one extra frame
	- one full domain-coverage window if the goal is to inspect palette traversal fidelity
- Mixed animated runs with multiple independent cycle parameters should use the slowest relevant cycle plus one extra frame for cycle coverage, and may need substantially longer runs if the goal is domain-level inspection rather than behavioral smoke coverage.
- If the goal is exact loop closure rather than first-pass coverage, use the least common multiple of the active cycle lengths and then add one extra frame.

Rule for matrix spec files:

- When we create reusable matrix spec files under `tools/native_render_simulator/` or similar checked-in locations, they should always produce at least `15000 ms` of output, even if the analytical minimum runtime for the scenario is shorter.
- Treat the per-row `Minimum runtime` values below as the lower bound needed to reveal the behavior, and treat `15000 ms` as the default artifact length for checked-in matrix run documents unless a longer duration is required.

For the matrix below, the listed minimum runtime values are aimed at adequate inspection coverage, not exact-repeat closure. For palette-traversal runs, prefer `16384 ms` or higher when the actual review goal is stop-domain coverage rather than coarse behavioral confirmation.

## WLED Fixed Palettes

These are useful as fixed reference sources because they are stable and visually distinctive. In PicoLED simulator input, use them as stop-string palettes rather than registered palette ids.

The stop strings below are direct adaptations of the corresponding WLED gradient definitions from `c:\ode\wled\wled00\palettes.h`:

- `Fire` (`lava_gp`): `0,000000|185,120000|386,710000|434,8E0301|478,AF1101|586,D52C02|699,FF5204|755,FF7304|811,FF9C04|875,FFCB04|939,FFFF04|979,FFFF47|1023,FFFFFF`
- `Icefire` (`fierce_ice_gp`): `0,000000|237,00092D|478,0026FF|598,0364FF|723,17C7FF|871,64EBFF|1023,FFFFFF`
- `Tiamat` (`Tiamat_gp`): `0,01020E|132,020523|402,0D875C|482,2BFFC1|562,F707F9|643,C111D0|723,27FF9A|803,04D5EC|883,27FC87|964,C1D5FD|1023,FFF9FF`
- `Orangery` (`Orangery_gp`): `0,FF5F17|120,FF5200|241,DF0D08|361,902C02|482,FF6E11|602,FF4500|723,9E0D0B|843,F15211|1023,D52504`
- `Pink Candy` (`pink_candy_gp`): `0,FFFFFF|181,070CFF|450,E3017F|562,FFFFFF|622,E3017F|787,2D0163|1023,FFFFFF`

## Generator Palettes

These rows exercise the built-in generator palette catalog currently exposed by PicoLED:

- `lw.rainbow`
- `lw.temporal-rainbow`
- `lw.random-smooth`
- `lw.random-cycle`

## Module-Contributed Constructable Palettes

These palettes are not part of the small built-in generator set in `PaletteCatalogStore::begin()`, but they are still real registered palette ids in the runtime/module model and should be treated as constructable simulator palette sources.

- `effects.fire.chroma-palette` from `effects.fire`

Suggested module palette coverage:

| Run family | Palette | Suggested effect chain | Key parameters | Minimum runtime | Why it matters |
| --- | --- | --- | --- | --- | --- |
| fire-chroma-fill | `effects.fire.chroma-palette` | `effects.core.default` | fill `scroll_rate=0`; palette `palette_resolution=64`, `cooling_bias=55`, `flare_intensity=120`, `phase_rate=128`, `hotspot_threshold=176` | `16384 ms` | Verifies that module-contributed palettes are constructable and that palette-owned fire evolution updates over time |
| fire-chroma-colorloop | `effects.fire.chroma-palette` | `effects.core.colorloop` | colorloop `scroll_rate=4`; palette `palette_resolution=64`, `phase_rate=128` | `16384 ms` | Verifies interaction between source-side palette scrolling and fire-palette self-evolution |
| fire-chroma-space-overlay | `effects.fire.chroma-palette` | `effects.core.default` + `effects.core.intensity-in-space-overlay` | fill `scroll_rate=0`; overlay `drift_rate=4`, `waveform=triangle`; palette `phase_rate=128` | `16384 ms` | Verifies that the fire chroma palette behaves sensibly under post-color space-domain intensity shaping |

Suggested fire module effect coverage:

| Run family | Palette | Suggested effect chain | Key parameters | Minimum runtime | Why it matters |
| --- | --- | --- | --- | --- | --- |
| fire-chroma-brightness-auto-fill | `effects.fire.chroma-palette` | `effects.core.default` + `effects.fire.brightness-overlay` | fill `scroll_rate=0`; fire overlay `minimum_level=0.125`, `maximum_level=1.0`, `hotspot_source=auto`; palette `palette_resolution=64`, `cooling_bias=55`, `flare_intensity=120`, `phase_rate=128`, `hotspot_threshold=176` | `16384 ms` | Verifies the intended fire-module pairing where encoded hotspot metadata from the fire chroma palette drives the fire brightness overlay |
| fire-chroma-brightness-encoded-fill | `effects.fire.chroma-palette` | `effects.core.default` + `effects.fire.brightness-overlay` | fill `scroll_rate=0`; fire overlay `minimum_level=0.125`, `maximum_level=1.0`, `hotspot_source=encoded_only`; palette `palette_resolution=64`, `cooling_bias=55`, `flare_intensity=120`, `phase_rate=128`, `hotspot_threshold=176` | `16384 ms` | Proves the explicit encoded-hotspot path works without falling back to derived brightness estimation |
| fire-chroma-brightness-encoded-complement-fill | `effects.fire.chroma-palette` | `effects.core.default` + `effects.fire.brightness-overlay` + `effects.core.complement-overlay` | fill `scroll_rate=0`; fire overlay `minimum_level=0.125`, `maximum_level=1.0`, `hotspot_source=encoded_only`; complement overlay `blend_amount=1.0`, `rgb_only=true`; palette `palette_resolution=64`, `cooling_bias=55`, `flare_intensity=120`, `phase_rate=128`, `hotspot_threshold=176` | `16384 ms` | Verifies the encoded fire hotspot path remains well-behaved when a downstream color remap overlay runs after fire brightness shaping |
| fire-chroma-brightness-derived-fill | `effects.fire.chroma-palette` | `effects.core.default` + `effects.fire.brightness-overlay` | fill `scroll_rate=0`; fire overlay `minimum_level=0.125`, `maximum_level=1.0`, `hotspot_source=derived_only`; palette `palette_resolution=64`, `cooling_bias=55`, `flare_intensity=120`, `phase_rate=128`, `hotspot_threshold=176` | `16384 ms` | Compares the derived warm-brightness fallback path against the encoded-hotspot path on the same fire source |
| fire-chroma-colorloop-brightness-auto | `effects.fire.chroma-palette` | `effects.core.colorloop` + `effects.fire.brightness-overlay` | colorloop `scroll_rate=4`; fire overlay `minimum_level=0.125`, `maximum_level=1.0`, `hotspot_source=auto`; palette `palette_resolution=64`, `phase_rate=128` | `16384 ms` | Verifies that fire brightness shaping remains coherent when the fire palette is also being scrolled by a source-stage effect |

Suggested generator palette matrix:

| Run family | Palette | Suggested effect chain | Key parameters | Minimum runtime | Why it matters |
| --- | --- | --- | --- | --- | --- |
| generator-fill-rainbow | `lw.rainbow` | `effects.core.default` | `scroll_rate=4` | `16384 ms` | Baseline registered generator sampling without extra overlay complexity |
| generator-fill-temporal-rainbow | `lw.temporal-rainbow` | `effects.core.default` | `scroll_rate=4`, `step_index=0`, `hue_offset=96` | `16384 ms` | Verifies time-aware palette sampling and parameter application |
| generator-fill-random-smooth | `lw.random-smooth` | `effects.core.default` | `scroll_rate=4`, `seed=7`, `progress_step=12` | `16384 ms` | Catches determinism and smooth interpolation issues |
| generator-fill-random-cycle | `lw.random-cycle` | `effects.core.default` | `scroll_rate=4`, `seed=7`, `cycle_step=8` | `16384 ms` | Catches deterministic stepped palette churn and palette wrapping behavior |

## Core Matrix

This is the primary recommended simulation matrix.

| Run family | Palette | Suggested effect chain | Key parameters | Minimum runtime | Notes |
| --- | --- | --- | --- | --- | --- |
| wled-orangery-fill | `Orangery` stop string | `effects.core.default` | `scroll_rate=4` | `16384 ms` | Warm fixed-palette baseline |
| wled-pink-candy-fill | `Pink Candy` stop string | `effects.core.default` | `scroll_rate=4` | `16384 ms` | High-contrast white to magenta transitions |
| wled-tiamat-fill | `Tiamat` stop string | `effects.core.default` | `scroll_rate=4` | `16384 ms` | Broad hue-span fixed reference |
| wled-icefire-fill | `Icefire` stop string | `effects.core.default` | `scroll_rate=4` | `16384 ms` | Cold palette and highlight behavior |
| wled-fire-fill | `Fire` stop string | `effects.core.default` | `scroll_rate=4` | `16384 ms` | Ember-to-white heat ramp reference |
| colorloop-rgb-bare | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` | `scroll_rate=4`; `pixelCount=1300` | `15000 ms` | Pure animated ColorLoop baseline; reference for overlay comparison runs |
| colorloop-space-rgb-sine | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-space-overlay` | colorloop `scroll_rate=0`; overlay `drift_rate=1`, `waveform=sine`; `pixelCount=1300` | `15000 ms` | ColorLoop frozen at palette start; spatial sine sweep across full RGB ramp |
| colorloop-space-rgb-triangle | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-space-overlay` | colorloop `scroll_rate=0`; overlay `drift_rate=1`, `waveform=triangle`; `pixelCount=1300` | `15000 ms` | Triangle waveform spatial sweep; linear ramp symmetry check |
| colorloop-space-rgb-saw | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-space-overlay` | colorloop `scroll_rate=0`; overlay `drift_rate=1`, `waveform=saw`; `pixelCount=1300` | `15000 ms` | Saw waveform; spatial wrap-edge behavior check |
| colorloop-space-rgb-pulse | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-space-overlay` | colorloop `scroll_rate=0`; overlay `drift_rate=1`, `waveform=pulse`; `pixelCount=1300` | `15000 ms` | Hard-threshold spatial banding against solid R/G/B zones |
| colorloop-space-rgb-eased-breathe | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-space-overlay` | colorloop `scroll_rate=0`; overlay `drift_rate=1`, `waveform=eased_breathe`; `pixelCount=1300` | `15000 ms` | Eased nonlinear envelope check on a static RGB source |
| colorloop-time-rgb-sine | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-time-overlay` | colorloop `scroll_rate=0`; overlay `cycle_rate=1`, `waveform=sine`; `pixelCount=1300` | `15000 ms` | ColorLoop frozen at palette start; time-domain sine gating across full RGB ramp |
| colorloop-time-rgb-triangle | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-time-overlay` | colorloop `scroll_rate=0`; overlay `cycle_rate=1`, `waveform=triangle`; `pixelCount=1300` | `15000 ms` | Time-domain linear ramp symmetry check |
| colorloop-time-rgb-saw | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-time-overlay` | colorloop `scroll_rate=0`; overlay `cycle_rate=1`, `waveform=saw`; `pixelCount=1300` | `15000 ms` | Temporal wrap-edge behavior check |
| colorloop-time-rgb-pulse | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-time-overlay` | colorloop `scroll_rate=0`; overlay `cycle_rate=1`, `waveform=pulse`; `pixelCount=1300` | `15000 ms` | On-off temporal gating against solid R/G/B zones |
| colorloop-time-rgb-eased-breathe | `0,FF0000\|511,00FF00\|1023,0000FF` | `effects.core.colorloop` + `effects.core.intensity-in-time-overlay` | colorloop `scroll_rate=0`; overlay `cycle_rate=1`, `waveform=eased_breathe`; `pixelCount=1300` | `15000 ms` | Temporal eased envelope check on a static RGB source |
| fill-single-color-space-sine | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-space-overlay` | fill `scroll_rate=0`; overlay `drift_rate=4`, `waveform=sine` | `16384 ms` | Requested single-color spatial waveform sweep anchor |
| fill-single-color-space-triangle | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-space-overlay` | fill `scroll_rate=0`; overlay `drift_rate=4`, `waveform=triangle` | `16384 ms` | Spatial envelope linearity check |
| fill-single-color-space-saw | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-space-overlay` | fill `scroll_rate=0`; overlay `drift_rate=4`, `waveform=saw` | `16384 ms` | Spatial wrap-edge behavior check |
| fill-single-color-space-pulse | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-space-overlay` | fill `scroll_rate=0`; overlay `drift_rate=4`, `waveform=pulse` | `16384 ms` | Hard-threshold spatial banding check |
| fill-single-color-space-eased-breathe | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-space-overlay` | fill `scroll_rate=0`; overlay `drift_rate=4`, `waveform=eased_breathe` | `16384 ms` | Nonlinear eased envelope check |
| fill-single-color-time-sine | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-time-overlay` | fill `scroll_rate=0`; overlay `cycle_rate=4`, `waveform=sine` | `16384 ms` | Added to close the duplicated-request gap with time-domain coverage |
| fill-single-color-time-triangle | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-time-overlay` | fill `scroll_rate=0`; overlay `cycle_rate=4`, `waveform=triangle` | `16384 ms` | Time-domain linear ramp check |
| fill-single-color-time-saw | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-time-overlay` | fill `scroll_rate=0`; overlay `cycle_rate=4`, `waveform=saw` | `16384 ms` | Temporal wrap-edge behavior check |
| fill-single-color-time-pulse | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-time-overlay` | fill `scroll_rate=0`; overlay `cycle_rate=4`, `waveform=pulse` | `16384 ms` | On-off gating behavior check |
| fill-single-color-time-eased-breathe | `0,FF4000|1023,FF4000` | `effects.core.default` + `effects.core.intensity-in-time-overlay` | fill `scroll_rate=0`; overlay `cycle_rate=4`, `waveform=eased_breathe` | `16384 ms` | Temporal eased envelope check |

## Extra Coverage Worth Adding

These are the main expansions worth keeping because they cover failure modes not exercised by the requested matrix.

| Run family | Palette | Suggested effect chain | Key parameters | Minimum runtime | Why add it |
| --- | --- | --- | --- | --- | --- |
| generator-colorloop-rainbow | `lw.rainbow` | `effects.core.colorloop` | `scroll_rate=4`, `palette_step=1` | `16384 ms` | Pure registered-palette ColorLoop baseline |
| generator-colorloop-temporal-rainbow | `lw.temporal-rainbow` | `effects.core.colorloop` | `scroll_rate=4`, `hue_offset=64`, `step_index=3` | `16384 ms` | Exposes interaction between source motion and generator parameters |
| fire-space-overlay | `Fire` stop string | `effects.core.default` + `effects.core.intensity-in-space-overlay` | fill `scroll_rate=0`; overlay `waveform=triangle`, `drift_rate=4` | `16384 ms` | Useful for ember-ramp attenuation checks |
| icefire-time-overlay | `Icefire` stop string | `effects.core.default` + `effects.core.intensity-in-time-overlay` | fill `scroll_rate=0`; overlay `waveform=eased_breathe`, `cycle_rate=4` | `16384 ms` | Useful for highlight clipping and cool-tone fade checks |
| background-fill-comparison | `Tiamat` stop string | `effects.core.default` + intensity overlay variants | compare `background_mode=black` vs `fill` | `16384 ms` | Catches overlay background compositing regressions |
| palette-step-stress | `lw.random-cycle` | `effects.core.default` | `scroll_rate=8`, `palette_step=3` | `16384 ms` | Catches off-by-one and uneven sampling issues |

## Suggested Multi-Run Layout

For actual simulator input files, split the matrix into smaller themed documents instead of one giant all-in run:

- `fixed-wled-fill-runs.json`: all fixed WLED palette baselines
- `generator-palette-runs.json`: all registered generator palette runs
- `colorloop-overlay-runs.json`: ColorLoop plus space/time overlay combinations
- `waveform-sweep-runs.json`: single-color Fill plus full waveform sweeps
- `stress-runs.json`: palette-step, background-mode, and determinism checks
- `fire-module-runs.json`: fire module palette coverage plus the fire brightness overlay interaction runs

That keeps each output set readable and makes it easier to diff one behavior family at a time.

When generating those reusable spec files, set each run's `durationMs` to at least `15000` unless the test specifically needs a longer window for loop closure, slow-cycle coverage, or long-horizon determinism checks.

## Recommended First Pass

If you only want a compact first-pass regression set, start with these eight runs:

- `wled-orangery-fill`
- `wled-tiamat-fill`
- `wled-fire-fill`
- `generator-fill-random-smooth`
- `generator-fill-temporal-rainbow`
- `colorloop-space-rgb-sine`
- `colorloop-time-rgb-sine`
- `fill-single-color-space-pulse`

That set covers fixed palettes, generator palettes, source motion, space-domain modulation, time-domain modulation, and hard-threshold waveform behavior with minimal output volume.