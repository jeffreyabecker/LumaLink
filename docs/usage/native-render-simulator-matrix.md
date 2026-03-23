# Native Render Simulator — Isolation Test Matrix

This matrix defines a comprehensive suite of simulator runs designed to test the visual quality of every in-tree effect, overlay, and palette in isolation. Each run targets exactly one variable — one parameter being varied against a fixed, neutral context — so that visual artifacts, regressions, and incorrect parameter handling are immediately attributable to the parameter under test.

Use these runs with the simulator contract in `docs/usage/native-render-simulator.md`.

---

## Design Principles

1. **One variable per run.** Each run varies exactly one effect or overlay parameter. All other parameters are held at their documented defaults or at a fixed neutral value.
2. **Neutral reference palettes.** Effect tests use a known multi-color reference palette so the effect's spatial/temporal behavior is visible against distinct color zones. Overlay tests use a single-color reference so the overlay's intensity shaping is the only visible variable.
3. **Minimal base effect for overlay tests.** Every overlay test uses a static Fill (`scroll_rate=0`) so the overlay is the only thing moving.
4. **No overlay stacking in isolation runs.** Each overlay is tested alone. Multi-overlay composition is out of scope for this matrix except in the Fire Module Integration section, where the fire brightness overlay is architecturally coupled to the fire chroma palette.
5. **All enum values covered.** Every enum parameter gets one run per enum value.
6. **Continuous parameters sampled.** Non-enum parameters get runs at two or three representative values (typically: low, mid, high or default + one extreme).
7. **Palette parameter accuracy is out of scope.** For registered generator and module palettes, the matrix verifies that each palette type produces reasonable visual output. Per-parameter accuracy sweeps of palette-owned settings (e.g., `stop_count`, `saturation`) are not included.

---

## Reference Fixtures

### Palettes

| Alias | Stop string / ID | Purpose |
| --- | --- | --- |
| **Neutral RGB** | `0,FF0000\|511,00FF00\|1023,0000FF` | Multi-color reference for effect parameter tests. Three distinct hue zones make spatial sampling, blend, and wrap behavior obvious. |
| **Single Color** | `0,FF4000\|1023,FF4000` | Warm orange flat fill for overlay isolation. Removes all palette-driven color variation so only intensity shaping is visible. |
| **Neutral White** | `0,FFFFFF\|1023,FFFFFF` | Pure white flat fill for brightness-only overlay checks where hue must not distract. |

### Base Effects

| Alias | Config | Purpose |
| --- | --- | --- |
| **Static Fill** | `effects.core.default`, `scroll_rate=0`, `scale_palette=true`, `palette_step=1` | Motionless base for overlay isolation. |
| **Scrolling Fill** | `effects.core.default`, `scroll_rate=4`, `scale_palette=true`, `palette_step=1` | Standard animated base for effect-parameter sweeps. |

### WLED Fixed Stop-String Palettes

Stable, visually distinctive reference palettes adapted from WLED gradient definitions:

- **Fire** (`lava_gp`): `0,000000|185,120000|386,710000|434,8E0301|478,AF1101|586,D52C02|699,FF5204|755,FF7304|811,FF9C04|875,FFCB04|939,FFFF04|979,FFFF47|1023,FFFFFF`
- **Icefire** (`fierce_ice_gp`): `0,000000|237,00092D|478,0026FF|598,0364FF|723,17C7FF|871,64EBFF|1023,FFFFFF`
- **Tiamat** (`Tiamat_gp`): `0,01020E|132,020523|402,0D875C|482,2BFFC1|562,F707F9|643,C111D0|723,27FF9A|803,04D5EC|883,27FC87|964,C1D5FD|1023,FFF9FF`
- **Orangery** (`Orangery_gp`): `0,FF5F17|120,FF5200|241,DF0D08|361,902C02|482,FF6E11|602,FF4500|723,9E0D0B|843,F15211|1023,D52504`
- **Pink Candy** (`pink_candy_gp`): `0,FFFFFF|181,070CFF|450,E3017F|562,FFFFFF|622,E3017F|787,2D0163|1023,FFFFFF`

---

## Conventions

Unless a row overrides them, every run uses:

| Field | Value |
| --- | --- |
| `pixelCount` | `144` (spatial overlays: `300`) |
| `durationMs` | `15000` |
| `outputFormat` | `RGB8` |

All spec files use `durationMs` of at least `15000`. Runs requiring longer windows for cycle coverage note the override explicitly.

Timing reference: `scroll_rate`, `drift_rate`, `travel_rate`, `cycle_rate`, and `churn_rate` are seconds-per-full-cycle. `0` or non-positive freezes the animation path. `durationMs` in simulator JSON is a raw tick count; there is no ms-to-ticks conversion.

---

## Section 1 — Palette Visual Baselines

One run per palette type using Static Fill to show the palette's native color distribution, plus one scrolling run to confirm animated traversal.

**Spec file:** `specs/palettes/generator-baselines.json` (multi-run)

| Run name | Palette | `scroll_rate` | Visual target |
| --- | --- | --- | --- |
| `rainbow-static` | `lw.rainbow` | `0` | Full hue spectrum laid out spatially; no motion |
| `rainbow-scroll` | `lw.rainbow` | `4` | Smooth animated hue rotation |
| `temporal-rainbow-static` | `lw.temporal-rainbow` | `0` | Hue distribution at initial time step |
| `temporal-rainbow-scroll` | `lw.temporal-rainbow` | `4` | Time-aware palette evolution during scroll |
| `random-smooth-static` | `lw.random-smooth` (`seed=7`) | `0` | Deterministic smooth gradient at rest |
| `random-smooth-scroll` | `lw.random-smooth` (`seed=7`) | `4` | Smooth interpolation under motion |
| `random-cycle-static` | `lw.random-cycle` (`seed=7`) | `0` | Deterministic stepped palette at rest |
| `random-cycle-scroll` | `lw.random-cycle` (`seed=7`) | `4` | Stepped palette churn under motion |

**Spec file:** `specs/palettes/fire-chroma-baseline.json` (multi-run)

| Run name | Palette | `scroll_rate` | Visual target |
| --- | --- | --- | --- |
| `fire-chroma-static` | `effects.fire.chroma-palette` (default params) | `0` | Fire heat-field color distribution; palette self-evolves via `phase_rate` |
| `fire-chroma-scroll` | `effects.fire.chroma-palette` (default params) | `4` | Heat field plus scroll interaction |

**Spec file:** `specs/palettes/wled-stop-baselines.json` (multi-run)

| Run name | Palette | `scroll_rate` | Visual target |
| --- | --- | --- | --- |
| `wled-fire-static` | Fire stop string | `0` | Ember-to-white heat ramp at rest |
| `wled-icefire-static` | Icefire stop string | `0` | Cold-to-white ramp at rest |
| `wled-tiamat-static` | Tiamat stop string | `0` | Broad multi-hue distribution at rest |
| `wled-orangery-static` | Orangery stop string | `0` | Warm orange palette at rest |
| `wled-pink-candy-static` | Pink Candy stop string | `0` | High-contrast white/magenta at rest |

---

## Section 2 — Fill Effect (`effects.core.default`)

Palette: **Neutral RGB** unless noted. Base config: `scroll_rate=4`, `scale_palette=true`, `palette_step=1`. Each subsection varies one parameter.

Out of scope: `wrap_mode`, `blend_mode`, and `scale_palette` are LumaWave palette-engine concerns and are not tested in this matrix.

### 2.1 `scroll_rate`

**Spec file:** `specs/effects/fill-scroll-rate.json`

| Run name | `scroll_rate` | Visual target |
| --- | --- | --- |
| `fill-scroll-static` | `0` | No motion; spatial palette snapshot |
| `fill-scroll-fast` | `1` | Fast 1-second cycle; confirm smooth motion at speed |
| `fill-scroll-default` | `10` | Default 10-second cycle; standard cadence |

### 2.2 `palette_step`

**Spec file:** `specs/effects/fill-palette-step.json`

| Run name | `palette_step` | Visual target |
| --- | --- | --- |
| `fill-step-1` | `1` | Default single-step advance |
| `fill-step-4` | `4` | Coarser sampling; visible skip if palette has fine detail |
| `fill-step-16` | `16` | Aggressive skip; large palette regions omitted |

---

## Section 3 — ColorLoop Effect (`effects.core.colorloop`)

Palette: **Neutral RGB**. Base config: `scroll_rate=6`, `phase_offset_fraction=0`, `palette_step=1`.

ColorLoop samples one palette color for the full strip on each render pass, so the visible motion is temporal color stepping of a uniform strip rather than a spatial palette gradient.

Out of scope: `scale_palette` is a LumaWave palette-engine concern and is not tested in this matrix.

### 3.1 `scroll_rate`

**Spec file:** `specs/effects/colorloop-scroll-rate.json`

| Run name | `scroll_rate` | Visual target |
| --- | --- | --- |
| `colorloop-scroll-fast` | `1` | Fast 1-second full-strip color cycle |
| `colorloop-scroll-default` | `6` | Default 6-second full-strip color cycle |

### 3.2 `phase_offset_fraction`

**Spec file:** `specs/effects/colorloop-phase-offset.json`

| Run name | `phase_offset_fraction` | Visual target |
| --- | --- | --- |
| `colorloop-offset-0` | `0.0` | Strip starts at palette domain position 0 |
| `colorloop-offset-quarter` | `0.25` | Strip starts 25% into the palette; visible initial hue shift |
| `colorloop-offset-half` | `0.5` | Strip starts at palette midpoint |

### 3.3 `palette_step`

**Spec file:** `specs/effects/colorloop-palette-step.json`

| Run name | `palette_step` | Visual target |
| --- | --- | --- |
| `colorloop-step-1` | `1` | Default temporal palette update cadence |
| `colorloop-step-8` | `8` | Coarser temporal palette updates where the active palette supports stepping |

---

## Section 4 — Wipe Travel Effect (`effects.core.wipe-travel`)

Palette: **Neutral RGB**. Base config: `travel_rate=2`, `edge_softness=0`, `background_mode=black`, `travel_mode=one_way_reset`, `palette_step=1`.

Out of scope: `scale_palette` is a LumaWave palette-engine concern and is not tested in this matrix.

### 4.1 `travel_mode`

**Spec file:** `specs/effects/wipe-travel-mode.json`

| Run name | `travel_mode` | Visual target |
| --- | --- | --- |
| `wipe-mode-one-way` | `one_way_reset` | Wipe travels one direction then snaps back |
| `wipe-mode-bounce` | `bounce_refill` | Wipe reverses at end; smooth bounce cycle |

### 4.2 `edge_softness`

**Spec file:** `specs/effects/wipe-edge-softness.json`

| Run name | `edge_softness` | Visual target |
| --- | --- | --- |
| `wipe-soft-0` | `0.0` | Hard pixel-sharp wipe edge |
| `wipe-soft-half` | `0.5` | Moderate feathered transition zone |
| `wipe-soft-full` | `1.0` | Maximum feathering; wide gradient at wipe front |

### 4.3 `background_mode`

**Spec file:** `specs/effects/wipe-background-mode.json`

| Run name | `background_mode` | Visual target |
| --- | --- | --- |
| `wipe-bg-black` | `black` | Uncovered region is black |
| `wipe-bg-white` | `white` | Uncovered region is white |
| `wipe-bg-fill` | `fill` | Uncovered region holds source color |
| `wipe-bg-fill-comp` | `fill_complimentary` | Uncovered region is complement of source |
| `wipe-bg-brightest` | `brightest` | Uncovered region is brightest source pixel |
| `wipe-bg-darkest` | `darkest` | Uncovered region is darkest source pixel |
| `wipe-bg-average` | `average` | Uncovered region is average source color |
| `wipe-bg-brightest-comp` | `brightest_complimentary` | Complement of brightest source |
| `wipe-bg-darkest-comp` | `darkest_complimentary` | Complement of darkest source |
| `wipe-bg-average-comp` | `average_complimentary` | Complement of average source |

### 4.4 `travel_rate`

**Spec file:** `specs/effects/wipe-travel-rate.json`

| Run name | `travel_rate` | Visual target |
| --- | --- | --- |
| `wipe-rate-fast` | `0.5` | Fast half-second wipe |
| `wipe-rate-default` | `2` | Default 2-second wipe |
| `wipe-rate-slow` | `10` | Slow 10-second wipe |

### 4.5 `palette_step`

**Spec file:** `specs/effects/wipe-palette-step.json`

| Run name | `palette_step` | Visual target |
| --- | --- | --- |
| `wipe-step-1` | `1` | Default single-step advance |
| `wipe-step-8` | `8` | Coarser step; visible sampling skip |

---

## Section 5 — Intensity In Time Overlay (`effects.core.intensity-in-time-overlay`)

Palette: **Single Color**. Base effect: **Static Fill**. `pixelCount=48` (time overlay produces spatially uniform output, so fewer pixels are sufficient). Overlay base config: `cycle_rate=4`, `phase_offset_fraction=0`, `phase_skew=0.5`, `minimum_level=0`, `maximum_level=1`, `waveform=sine`, `background_mode=black`.

### 5.1 `waveform`

**Spec file:** `specs/overlays/time-waveform.json`

| Run name | `waveform` | Visual target |
| --- | --- | --- |
| `time-wf-sine` | `sine` | Smooth sinusoidal brightness envelope |
| `time-wf-triangle` | `triangle` | Linear ramp up and down; symmetric V shape |
| `time-wf-saw` | `saw` | Linear ramp with hard drop at wrap |
| `time-wf-pulse` | `pulse` | Binary on/off gating |
| `time-wf-eased-breathe` | `eased_breathe` | Nonlinear eased breathing envelope |

### 5.2 `background_mode`

Palette: **Neutral RGB** (multi-color needed to distinguish background modes). `waveform=sine` held constant.

**Spec file:** `specs/overlays/time-background-mode.json`

| Run name | `background_mode` | Visual target |
| --- | --- | --- |
| `time-bg-black` | `black` | Dimmed pixels go black |
| `time-bg-white` | `white` | Dimmed pixels go white |
| `time-bg-fill` | `fill` | Dimmed pixels hold source color |
| `time-bg-fill-comp` | `fill_complimentary` | Dimmed pixels show complement of source |
| `time-bg-brightest` | `brightest` | Dimmed pixels use brightest source pixel |
| `time-bg-darkest` | `darkest` | Dimmed pixels use darkest source pixel |
| `time-bg-average` | `average` | Dimmed pixels use average source color |
| `time-bg-brightest-comp` | `brightest_complimentary` | Complement of brightest |
| `time-bg-darkest-comp` | `darkest_complimentary` | Complement of darkest |
| `time-bg-average-comp` | `average_complimentary` | Complement of average |

### 5.3 `cycle_rate`

**Spec file:** `specs/overlays/time-cycle-rate.json`

| Run name | `cycle_rate` | Visual target |
| --- | --- | --- |
| `time-rate-fast` | `0.5` | Rapid half-second breathing |
| `time-rate-default` | `4` | Default 4-second cycle |
| `time-rate-slow` | `20` | Slow 20-second cycle; `durationMs=25000` |

### 5.4 `phase_offset_fraction`

**Spec file:** `specs/overlays/time-phase-offset.json`

| Run name | `phase_offset_fraction` | Visual target |
| --- | --- | --- |
| `time-phase-0` | `0.0` | Waveform starts at default phase |
| `time-phase-quarter` | `0.25` | Waveform shifted 25%; starts at different envelope position |
| `time-phase-half` | `0.5` | Waveform inverted relative to default start |

### 5.5 `phase_skew`

**Spec file:** `specs/overlays/time-phase-skew.json`

| Run name | `phase_skew` | Visual target |
| --- | --- | --- |
| `time-skew-0` | `0.0` | Maximum asymmetry toward fast attack |
| `time-skew-half` | `0.5` | Symmetric (default) |
| `time-skew-full` | `1.0` | Maximum asymmetry toward fast decay |

### 5.6 `minimum_level` / `maximum_level`

**Spec file:** `specs/overlays/time-levels.json`

| Run name | `minimum_level` | `maximum_level` | Visual target |
| --- | --- | --- | --- |
| `time-levels-full` | `0.0` | `1.0` | Full range; darkest to brightest |
| `time-levels-compressed` | `0.25` | `0.75` | Compressed range; never fully dark or bright |
| `time-levels-high-floor` | `0.5` | `1.0` | Never goes below half brightness |

### 5.7 `palette_step` (diagnostic)

**Spec file:** `specs/overlays/time-palette-step-diag.json`

| Run name | `palette_step` | Visual target |
| --- | --- | --- |
| `time-pstep-1` | `1` | Default; baseline reference |
| `time-pstep-16` | `16` | High step; confirm whether parameter has observable effect on intensity overlay |

---

## Section 6 — Intensity In Space Overlay (`effects.core.intensity-in-space-overlay`)

Palette: **Single Color**. Base effect: **Static Fill**. `pixelCount=300` (spatial overlay requires enough pixels to resolve waveform shape). Overlay base config: `drift_rate=4`, `phase_offset_fraction=0`, `phase_skew=0.5`, `minimum_level=0.2`, `maximum_level=1`, `waveform=sine`, `background_mode=black`.

### 6.1 `waveform`

**Spec file:** `specs/overlays/space-waveform.json`

| Run name | `waveform` | Visual target |
| --- | --- | --- |
| `space-wf-sine` | `sine` | Smooth sinusoidal spatial brightness wave |
| `space-wf-triangle` | `triangle` | Linear spatial ramp; symmetric V shape across strip |
| `space-wf-saw` | `saw` | Linear ramp with hard edge at spatial wrap |
| `space-wf-pulse` | `pulse` | Binary bright/dim spatial banding |
| `space-wf-eased-breathe` | `eased_breathe` | Nonlinear eased spatial envelope |

### 6.2 `background_mode`

Palette: **Neutral RGB**. `waveform=sine` held constant.

**Spec file:** `specs/overlays/space-background-mode.json`

| Run name | `background_mode` | Visual target |
| --- | --- | --- |
| `space-bg-black` | `black` | Dimmed pixels go black |
| `space-bg-white` | `white` | Dimmed pixels go white |
| `space-bg-fill` | `fill` | Dimmed pixels hold source color |
| `space-bg-fill-comp` | `fill_complimentary` | Complement of source in dim zones |
| `space-bg-brightest` | `brightest` | Brightest source pixel in dim zones |
| `space-bg-darkest` | `darkest` | Darkest source pixel in dim zones |
| `space-bg-average` | `average` | Average source color in dim zones |
| `space-bg-brightest-comp` | `brightest_complimentary` | Complement of brightest |
| `space-bg-darkest-comp` | `darkest_complimentary` | Complement of darkest |
| `space-bg-average-comp` | `average_complimentary` | Complement of average |

### 6.3 `drift_rate`

**Spec file:** `specs/overlays/space-drift-rate.json`

| Run name | `drift_rate` | Visual target |
| --- | --- | --- |
| `space-drift-static` | `0` | Frozen spatial waveform; no drift. `durationMs=100` sufficient. |
| `space-drift-fast` | `1` | Fast 1-second spatial cycle |
| `space-drift-default` | `8` | Default 8-second drift |

### 6.4 `phase_offset_fraction`

**Spec file:** `specs/overlays/space-phase-offset.json`

| Run name | `phase_offset_fraction` | Visual target |
| --- | --- | --- |
| `space-phase-0` | `0.0` | Waveform at default spatial origin |
| `space-phase-quarter` | `0.25` | Waveform shifted 25% along strip |
| `space-phase-half` | `0.5` | Waveform shifted to midpoint |

### 6.5 `phase_skew`

**Spec file:** `specs/overlays/space-phase-skew.json`

| Run name | `phase_skew` | Visual target |
| --- | --- | --- |
| `space-skew-0` | `0.0` | Asymmetric waveform; steep rise |
| `space-skew-half` | `0.5` | Symmetric (default) |
| `space-skew-full` | `1.0` | Asymmetric waveform; steep fall |

### 6.6 `minimum_level` / `maximum_level`

**Spec file:** `specs/overlays/space-levels.json`

| Run name | `minimum_level` | `maximum_level` | Visual target |
| --- | --- | --- | --- |
| `space-levels-full` | `0.0` | `1.0` | Full range; true black to full brightness |
| `space-levels-compressed` | `0.25` | `0.75` | Compressed range; never fully dark or bright |
| `space-levels-high-floor` | `0.5` | `1.0` | Never below half brightness |

### 6.7 `palette_step` (diagnostic)

**Spec file:** `specs/overlays/space-palette-step-diag.json`

| Run name | `palette_step` | Visual target |
| --- | --- | --- |
| `space-pstep-1` | `1` | Default; baseline reference |
| `space-pstep-16` | `16` | High step; confirm whether parameter has observable effect on intensity overlay |

---

## Section 7 — Sparkle Overlay (`effects.core.sparkle-overlay`)

Palette: **Single Color**. Base effect: **Static Fill**. Overlay base config: `churn_rate=0.15`, `density=0.12`, `background_mode=black`, `background_level=0`.

### 7.1 `churn_rate`

**Spec file:** `specs/overlays/sparkle-churn-rate.json`

| Run name | `churn_rate` | Visual target |
| --- | --- | --- |
| `sparkle-churn-fast` | `0.03` | Very rapid sparkle turnover |
| `sparkle-churn-default` | `0.15` | Default sparkle cadence |
| `sparkle-churn-slow` | `2.0` | Slow sparkle; long dwell time per lit pixel |

### 7.2 `density`

**Spec file:** `specs/overlays/sparkle-density.json`

| Run name | `density` | Visual target |
| --- | --- | --- |
| `sparkle-density-sparse` | `0.02` | Very few lit pixels per frame |
| `sparkle-density-default` | `0.12` | Default density |
| `sparkle-density-heavy` | `0.5` | Half the strip lit; approaches solid fill |

### 7.3 `background_level`

**Spec file:** `specs/overlays/sparkle-background-level.json`

| Run name | `background_level` | Visual target |
| --- | --- | --- |
| `sparkle-bglevel-0` | `0.0` | Non-sparkle pixels fully dark |
| `sparkle-bglevel-quarter` | `0.25` | Dim ambient base; sparkles pop above it |
| `sparkle-bglevel-half` | `0.5` | half-brightness base; reduced sparkle contrast |

### 7.4 `background_mode`

Palette: **Neutral RGB**.

**Spec file:** `specs/overlays/sparkle-background-mode.json`

| Run name | `background_mode` | Visual target |
| --- | --- | --- |
| `sparkle-bg-black` | `black` | Non-sparkle goes black |
| `sparkle-bg-white` | `white` | Non-sparkle goes white |
| `sparkle-bg-fill` | `fill` | Non-sparkle holds source color |
| `sparkle-bg-fill-comp` | `fill_complimentary` | Non-sparkle is complement |
| `sparkle-bg-brightest` | `brightest` | Non-sparkle is brightest source |
| `sparkle-bg-darkest` | `darkest` | Non-sparkle is darkest source |
| `sparkle-bg-average` | `average` | Non-sparkle is average source |
| `sparkle-bg-brightest-comp` | `brightest_complimentary` | Complement of brightest |
| `sparkle-bg-darkest-comp` | `darkest_complimentary` | Complement of darkest |
| `sparkle-bg-average-comp` | `average_complimentary` | Complement of average |

### 7.5 `palette_step` (diagnostic)

**Spec file:** `specs/overlays/sparkle-palette-step-diag.json`

| Run name | `palette_step` | Visual target |
| --- | --- | --- |
| `sparkle-pstep-1` | `1` | Default; baseline reference |
| `sparkle-pstep-16` | `16` | High step; confirm whether parameter has observable effect |

---

## Section 8 — Flicker Overlay (`effects.core.flicker-overlay`)

Palette: **Single Color**. Base effect: **Static Fill**. Overlay base config: `cycle_rate=1`, `flicker_depth=0.35`, `density=0.25`, `background_mode=black`.

### 8.1 `cycle_rate`

**Spec file:** `specs/overlays/flicker-cycle-rate.json`

| Run name | `cycle_rate` | Visual target |
| --- | --- | --- |
| `flicker-rate-fast` | `0.2` | Rapid flicker |
| `flicker-rate-default` | `1` | Default 1-second cycle |
| `flicker-rate-slow` | `5` | Slow atmospheric flicker |

### 8.2 `flicker_depth`

**Spec file:** `specs/overlays/flicker-depth.json`

| Run name | `flicker_depth` | Visual target |
| --- | --- | --- |
| `flicker-depth-subtle` | `0.1` | Barely perceptible flicker |
| `flicker-depth-default` | `0.35` | Default moderate flicker |
| `flicker-depth-extreme` | `0.9` | Near-total brightness variation |

### 8.3 `density`

**Spec file:** `specs/overlays/flicker-density.json`

| Run name | `density` | Visual target |
| --- | --- | --- |
| `flicker-density-sparse` | `0.05` | Few pixels flicker per cycle |
| `flicker-density-default` | `0.25` | Default density |
| `flicker-density-heavy` | `0.8` | Most pixels flicker; approaches full-strip modulation |

### 8.4 `background_mode`

Palette: **Neutral RGB**.

**Spec file:** `specs/overlays/flicker-background-mode.json`

| Run name | `background_mode` | Visual target |
| --- | --- | --- |
| `flicker-bg-black` | `black` | Flickered pixels dim to black |
| `flicker-bg-white` | `white` | Flickered pixels dim to white |
| `flicker-bg-fill` | `fill` | Flickered pixels hold source color |
| `flicker-bg-fill-comp` | `fill_complimentary` | Flickered pixels show complement |
| `flicker-bg-brightest` | `brightest` | Brightest source in dim zones |
| `flicker-bg-darkest` | `darkest` | Darkest source in dim zones |
| `flicker-bg-average` | `average` | Average source in dim zones |
| `flicker-bg-brightest-comp` | `brightest_complimentary` | Complement of brightest |
| `flicker-bg-darkest-comp` | `darkest_complimentary` | Complement of darkest |
| `flicker-bg-average-comp` | `average_complimentary` | Complement of average |

### 8.5 `palette_step` (diagnostic)

**Spec file:** `specs/overlays/flicker-palette-step-diag.json`

| Run name | `palette_step` | Visual target |
| --- | --- | --- |
| `flicker-pstep-1` | `1` | Default; baseline reference |
| `flicker-pstep-16` | `16` | High step; confirm whether parameter has observable effect |

---

## Section 9 — Complement Overlay (`effects.core.complement-overlay`)

Palette: **Neutral RGB**. Base effect: **Static Fill**. Overlay base config: `blend_amount=1.0`, `rgb_only=true`.

### 9.1 `blend_amount`

**Spec file:** `specs/overlays/complement-blend.json`

| Run name | `blend_amount` | Visual target |
| --- | --- | --- |
| `comp-blend-0` | `0.0` | No complement applied; output matches source |
| `comp-blend-half` | `0.5` | 50% blend toward complement; muted shifted colors |
| `comp-blend-full` | `1.0` | Full complement; R→cyan, G→magenta, B→yellow |

### 9.2 `rgb_only`

**Spec file:** `specs/overlays/complement-rgb-only.json`

Uses palette: **Neutral White** to make any W-channel difference visible if the output format were extended.

| Run name | `rgb_only` | `outputFormat` | Visual target |
| --- | --- | --- | --- |
| `comp-rgb-only-true` | `true` | `RGB8` | Only RGB channels complemented |
| `comp-rgb-only-false` | `false` | `RGB8` | All channels complemented; compare with `true` for difference |

---

## Section 10 — Fire Module Integration

The fire brightness overlay (`effects.fire.brightness-overlay`) is architecturally coupled to the fire chroma palette (`effects.fire.chroma-palette`). These runs use the intended pairing rather than neutral fixtures.

Palette: `effects.fire.chroma-palette` with `palette_resolution=64`, `cooling_bias=55`, `flare_intensity=120`, `phase_rate=128`, `hotspot_threshold=176`. Base effect: **Static Fill** (`scroll_rate=0`).

### 10.1 `hotspot_source`

**Spec file:** `specs/fire-module/fire-hotspot-source.json`

| Run name | `hotspot_source` | Visual target |
| --- | --- | --- |
| `fire-hotspot-auto` | `auto` | Runtime chooses encoded or derived; reference behavior |
| `fire-hotspot-encoded` | `encoded_only` | Explicit encoded metadata path; may differ from derived |
| `fire-hotspot-derived` | `derived_only` | Warm-brightness fallback estimation; compare to encoded |

### 10.2 `minimum_level` / `maximum_level`

**Spec file:** `specs/fire-module/fire-brightness-levels.json`

| Run name | `minimum_level` | `maximum_level` | Visual target |
| --- | --- | --- | --- |
| `fire-levels-default` | `0.125` | `1.0` | Default fire brightness range |
| `fire-levels-compressed` | `0.3` | `0.7` | Compressed range; reduced contrast |
| `fire-levels-full` | `0.0` | `1.0` | Full black-to-bright range |

### 10.3 Fire + ColorLoop interaction

Base effect: ColorLoop with `scroll_rate=4`. Tests that fire brightness shaping remains coherent when the palette is also being scrolled.

**Spec file:** `specs/fire-module/fire-colorloop.json`

| Run name | `hotspot_source` | Visual target |
| --- | --- | --- |
| `fire-colorloop-auto` | `auto` | Fire brightness + palette scroll combined |
| `fire-colorloop-encoded` | `encoded_only` | Encoded hotspot path under palette scroll |

### 10.4 Fire + Complement (multi-overlay integration)

Base effect: Static Fill. Fire brightness overlay followed by complement overlay. This is the only multi-overlay test in the matrix, validating that a downstream color remap doesn't break fire brightness shaping.

**Spec file:** `specs/fire-module/fire-complement.json`

| Run name | `hotspot_source` | Complement config | Visual target |
| --- | --- | --- | --- |
| `fire-comp-encoded` | `encoded_only` | `blend_amount=1.0`, `rgb_only=true` | Fire brightness + full complement; color remap after intensity shaping |

---

## Section 11 — Showcase Runs

These runs are not isolation tests. They are named, fully configured combinations designed to demonstrate specific visual aesthetics or validate a particular multi-parameter coupling. They are documented here so reviewers have a shared reference point.

### 11.1 Temporal Rainbow Breath Cycle

**Goal:** Each breath shows one distinct color from the temporal-rainbow palette, with a full fade to black between colors, producing a 2-second color-pulse rhythm.

**Spec file:** `specs/showcase/temporal-rainbow-breath.json`

**Run name:** `temporal-rainbow-breath-cycle`

| Field | Value |
| --- | --- |
| `pixelCount` | `48` |
| `durationMs` | `15000` |
| `outputFormat` | `RGB8` |
| Palette | `lw.temporal-rainbow`, `stop_count=8`, `saturation=255`, `brightness=255`, `hue_offset=0`, `step_index=0` |
| Fill | `scroll_rate=0`, `scale_palette=true`, `palette_step=1` |
| Overlay | `effects.core.intensity-in-time-overlay` |
| `waveform` | `eased_breathe` |
| `cycle_rate` | `2` (2-second breath cycle) |
| `minimum_level` | `0.0` (full fade to black at trough) |
| `maximum_level` | `1.0` (full brightness at peak) |
| `phase_skew` | `0.35` (shorter bright peak; longer dark valley between pulses) |
| `phase_offset_fraction` | `0.0` |
| `background_mode` | `black` |

The temporal-rainbow palette advances its hue over time independently of the intensity overlay. With `scroll_rate=0` there is no spatial scrolling — the observable color change between pulses comes entirely from the temporal-rainbow's own time-based hue advancement. The reviewer should see a strip that fully pulses on and off every 2 seconds, with each successive pulse showing a shifted hue.

---

## Spec File Organization

All spec files live under `tools/native_render_simulator/specs/` using multi-run JSON format. Proposed directory layout:

```
specs/
  palettes/
    generator-baselines.json
    fire-chroma-baseline.json
    wled-stop-baselines.json
  effects/
    fill-scroll-rate.json
    fill-palette-step.json
    colorloop-scroll-rate.json
    colorloop-phase-offset.json
    colorloop-palette-step.json
    wipe-travel-mode.json
    wipe-edge-softness.json
    wipe-background-mode.json
    wipe-travel-rate.json
    wipe-palette-step.json
  overlays/
    time-waveform.json
    time-background-mode.json
    time-cycle-rate.json
    time-phase-offset.json
    time-phase-skew.json
    time-levels.json
    time-palette-step-diag.json
    space-waveform.json
    space-background-mode.json
    space-drift-rate.json
    space-phase-offset.json
    space-phase-skew.json
    space-levels.json
    space-palette-step-diag.json
    sparkle-churn-rate.json
    sparkle-density.json
    sparkle-background-level.json
    sparkle-background-mode.json
    sparkle-palette-step-diag.json
    flicker-cycle-rate.json
    flicker-depth.json
    flicker-density.json
    flicker-background-mode.json
    flicker-palette-step-diag.json
    complement-blend.json
    complement-rgb-only.json
  fire-module/
    fire-hotspot-source.json
    fire-brightness-levels.json
    fire-colorloop.json
    fire-complement.json
  showcase/
    temporal-rainbow-breath.json
```

---

## Run Count Summary

| Section | Spec files | Total runs |
| --- | --- | --- |
| Palette baselines | 3 | 15 |
| Fill effect | 2 | 6 |
| ColorLoop effect | 3 | 7 |
| Wipe Travel effect | 5 | 17 |
| Intensity In Time overlay | 7 | 28 |
| Intensity In Space overlay | 7 | 28 |
| Sparkle overlay | 5 | 19 |
| Flicker overlay | 5 | 19 |
| Complement overlay | 2 | 5 |
| Fire module integration | 4 | 8 |
| Showcase runs | 1 | 1 |
| **Total** | **44** | **153** |

---

## Coverage Checklist

Every in-tree parameter appears in at least one isolation sweep above:

### Source Effects

| Effect | Parameter | Section |
| --- | --- | --- |
| Fill | `scroll_rate` | 2.1 |
| Fill | `palette_step` | 2.2 |
| ColorLoop | `scroll_rate` | 3.1 |
| ColorLoop | `phase_offset_fraction` | 3.2 |
| ColorLoop | `palette_step` | 3.3 |
| Wipe Travel | `travel_rate` | 4.4 |
| Wipe Travel | `edge_softness` | 4.2 |
| Wipe Travel | `background_mode` (10 values) | 4.3 |
| Wipe Travel | `travel_mode` (2 values) | 4.1 |
| Wipe Travel | `palette_step` | 4.5 |

### Filter Overlays

| Overlay | Parameter | Section |
| --- | --- | --- |
| Intensity In Time | `waveform` (5 values) | 5.1 |
| Intensity In Time | `background_mode` (10 values) | 5.2 |
| Intensity In Time | `cycle_rate` | 5.3 |
| Intensity In Time | `phase_offset_fraction` | 5.4 |
| Intensity In Time | `phase_skew` | 5.5 |
| Intensity In Time | `minimum_level` / `maximum_level` | 5.6 |
| Intensity In Time | `palette_step` (diagnostic) | 5.7 |
| Intensity In Space | `waveform` (5 values) | 6.1 |
| Intensity In Space | `background_mode` (10 values) | 6.2 |
| Intensity In Space | `drift_rate` | 6.3 |
| Intensity In Space | `phase_offset_fraction` | 6.4 |
| Intensity In Space | `phase_skew` | 6.5 |
| Intensity In Space | `minimum_level` / `maximum_level` | 6.6 |
| Intensity In Space | `palette_step` (diagnostic) | 6.7 |
| Sparkle | `churn_rate` | 7.1 |
| Sparkle | `density` | 7.2 |
| Sparkle | `background_level` | 7.3 |
| Sparkle | `background_mode` (10 values) | 7.4 |
| Sparkle | `palette_step` (diagnostic) | 7.5 |
| Flicker | `cycle_rate` | 8.1 |
| Flicker | `flicker_depth` | 8.2 |
| Flicker | `density` | 8.3 |
| Flicker | `background_mode` (10 values) | 8.4 |
| Flicker | `palette_step` (diagnostic) | 8.5 |
| Complement | `blend_amount` | 9.1 |
| Complement | `rgb_only` | 9.2 |
| Fire Brightness | `hotspot_source` (3 values) | 10.1 |
| Fire Brightness | `minimum_level` / `maximum_level` | 10.2 |

### Palettes

| Palette | Section |
| --- | --- |
| `lw.rainbow` | 1 |
| `lw.temporal-rainbow` | 1 |
| `lw.random-smooth` | 1 |
| `lw.random-cycle` | 1 |
| `effects.fire.chroma-palette` | 1, 10 |
| WLED Fire stop string | 1 |
| WLED Icefire stop string | 1 |
| WLED Tiamat stop string | 1 |
| WLED Orangery stop string | 1 |
| WLED Pink Candy stop string | 1 |