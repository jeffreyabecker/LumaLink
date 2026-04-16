**Effect Parameter Normalization**

Purpose
- Describe canonical normalization rules used by `modules/effects_core/firmware/effects` when applying effect parameters, with direct source references to the implementing functions.

**Normalization Rules**

- **Unit interval → `uint16` (0..65535):** clamp float input to [0.0, 1.0], then convert to a 16-bit unit representation (rounded). Implementation: `sanitizeUnitInterval` / `sanitizeUnitIntervalU16` in [modules/effects_core/firmware/effects/FixedPoint.h](modules/effects_core/firmware/effects/FixedPoint.h#L90-L97). Call sites parsing parameter values: `readUnitIntervalValue` and `readWaveformFractionValue` in [modules/effects_core/firmware/effects/ApplySettings.h](modules/effects_core/firmware/effects/ApplySettings.h#L86-L106).

- **Waveform fractions → `uint16` (0..65535):** same as unit interval but often explicitly clamped before conversion; see `readWaveformFractionValue` in [modules/effects_core/firmware/effects/ApplySettings.h](modules/effects_core/firmware/effects/ApplySettings.h#L99-L106).

- **Cycle duration (seconds) → `rendering_rate_t` (fixed-point rate):** accepts integer or float seconds; non-positive values produce a zero rate. Conversion uses `rateFromCycleDurationSeconds` and `rateFromFloatUnits`. Parser: `readCycleDurationValue` in [modules/effects_core/firmware/effects/ApplySettings.h](modules/effects_core/firmware/effects/ApplySettings.h#L51-L83). Fixed-point helpers are in [modules/effects_core/firmware/effects/FixedPoint.h](modules/effects_core/firmware/effects/FixedPoint.h#L1-L40).

- **Palette step → `uint32` (clamped):** integer input clamped to [0, MaxPaletteStep] where `MaxPaletteStep` is bounded by `PaletteDomainMaxIndex`. Parser: `readPaletteStepValue` in [modules/effects_core/firmware/effects/ApplySettings.h](modules/effects_core/firmware/effects/ApplySettings.h#L125-L137).

- **Enums:** string or integer values are mapped to enums via `addEnumValue` plumbing in [modules/effects_core/firmware/effects/DynamicSettingsApplicator.h](modules/effects_core/firmware/effects/DynamicSettingsApplicator.h#L73-L80). Mapping tables live alongside each enum (e.g., `WaveformMapping` in [modules/effects_core/firmware/effects/Waveform.h](modules/effects_core/firmware/effects/Waveform.h#L1-L40)).

- **Booleans:** parsed via `readBoolValue` and applied directly (see `addBoolValue` in [modules/effects_core/firmware/effects/DynamicSettingsApplicator.h](modules/effects_core/firmware/effects/DynamicSettingsApplicator.h#L67-L69)).

**Unit-space helpers (operate on 0..65535 representation)**
- `scaleUnitU16` — scaled multiplication in unit-space: [modules/effects_core/firmware/effects/FixedPoint.h](modules/effects_core/firmware/effects/FixedPoint.h#L101-L106).
- `interpolateUnitU16` — interpolate between two unit values by a unit factor: [modules/effects_core/firmware/effects/FixedPoint.h](modules/effects_core/firmware/effects/FixedPoint.h#L106-L118).
- `scaleClosedRatioToU16` — scale a closed integer ratio into unit-space (0..65535): [modules/effects_core/firmware/effects/FixedPoint.h](modules/effects_core/firmware/effects/FixedPoint.h#L147-L152).

**Where these parsers are wired into effects**
- The `ParameterApplicatorBuilder` and `DynamicSettingsApplicator` builders attach parsers to parameter IDs used by effects; see `addParsedValue`, `addCycleDurationValue`, `addUnitIntervalValue`, and `addWaveformFractionValue` in [modules/effects_core/firmware/effects/DynamicSettingsApplicator.h](modules/effects_core/firmware/effects/DynamicSettingsApplicator.h#L31-L63). The builder is used across effect headers such as `FillEffect.h`, `ColorLoopEffect.h`, `ComplementOverlay.h`, and `FlickerOverlay.h` to bind parameter IDs (e.g. `scroll_rate`, `blend_amount`, `palette_step`) to the normalization logic.

**Examples / common parameter ids**
- `scroll_rate`, `cycle_rate`, `drift_rate`, `travel_rate` → cycle-duration parser → `rendering_rate_t` ([ApplySettings.h](modules/effects_core/firmware/effects/ApplySettings.h#L51-L83)).
- `phase_offset_fraction`, `blend_amount`, `density`, `flicker_depth`, `minimum_level`, `maximum_level`, `phase_skew` → unit interval → `uint16` ([ApplySettings.h](modules/effects_core/firmware/effects/ApplySettings.h#L86-L106)).
- `palette_step` → clamped integer → `uint32` ([ApplySettings.h](modules/effects_core/firmware/effects/ApplySettings.h#L125-L137)).
- `wrap_mode`, `blend_mode`, `waveform`, `travel_mode`, `background_mode` → enums via `addEnumValue` ([DynamicSettingsApplicator.h](modules/effects_core/firmware/effects/DynamicSettingsApplicator.h#L73-L80)).
- `rgb_only`, `scale_palette` → boolean ([DynamicSettingsApplicator.h](modules/effects_core/firmware/effects/DynamicSettingsApplicator.h#L67-L69)).

Notes
- This document intentionally links to the canonical helpers rather than every effect header. Effects use the builders to connect parameters to these helpers; follow the builder usage in individual effect headers when adding new parameter IDs.

If you want, I can also:
- produce a JSON machine-readable manifest of these rules, or
- scan `modules/*` for any nonstandard normalization behavior and list exceptions.
