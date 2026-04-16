# Effects Helper Cleanup Punch List

## Scope

Review focus:

- `modules/effects_core/firmware/effects/ApplySettings.h`
- `modules/effects_core/firmware/effects/DynamicSettingsApplicator.h`
- `modules/effects_core/firmware/effects/FixedPoint.h`
- `modules/effects_core/firmware/effects/EffectSettingsJsonSupport.h`
- enum and mapping helpers in `BackgroundMode.h`, `BlendMode.h`, `TravelMode.h`, `Waveform.h`, and `WrapMode.h`

## Safe Remove Or Tighten First

- Remove `rateFromRawValue()` from `FixedPoint.h` if no non-test caller is added. Current workspace usage is test-only.
- Remove `ParameterApplicatorBuilder::build() const&` from `DynamicSettingsApplicator.h` if an lvalue builder path is not needed. Current call sites end with temporary `.build()` chains.
- Remove the unused `FireBrightnessOverlayParameterSettingsApplicator` private class and member in `modules/fire/firmware/FireBrightnessOverlay.h`. That consumer currently does not participate in any `setParameters(...)` path and keeps the dynamic applicator surface larger than necessary.

## Keep

- Keep `makeDefaultSampleOptions()` in `ApplySettings.h`. It is used by production effects such as color loop, wipe travel, flicker, sparkle, and intensity overlays.
- Keep the parser helpers in `ApplySettings.h`. They are live through `ParameterApplicatorBuilder` in production code even when some of them are also exercised directly by tests.
- Keep `rateFromCycleDurationSeconds()`, `computeTickCyclePhaseU16()`, `computeTickPalettePhaseIndex(uint16_t offset)`, `computeRateBasedScheduleHint()`, `scaleUnitU16()`, `interpolateUnitU16()`, `smoothstepUnitU16()`, `scaleRatioToU16()`, and `scaleClosedRatioToU16()`. Each has production callers.
- Keep `applyNormalizedEffectSettings()` in `EffectSettingsJsonSupport.h`. It is used by production JSON parameter paths in wipe travel, intensity-in-space, and fire brightness.
- Keep `BackgroundModeSpec`, `TravelModeSpec`, and `WaveformSpec`. They are referenced by production JSON specs.

## Consolidate Or Hide

- Move `decodeNormalizedEffectSettings()` into an internal helper namespace or local implementation detail if it remains only a helper for `applyNormalizedEffectSettings()`. Current external usage appears to be wrapper-only.
- Consolidate duplicate enum string tables. `BackgroundMode.h`, `TravelMode.h`, and `Waveform.h` each define both `*Mapping` arrays and `lumalink::json::enum_codec` value tables with the same strings.
- Consolidate palette sampling enum strings in one place. `BlendMode.h` and `WrapMode.h` expose mapping arrays, while the actual JSON codecs live separately in `SampleOptionsSpec.h`.
- Stop exporting individual enum label constants when they are only consumed by tests. Most `BackgroundMode*`, `TravelMode*`, `BlendMode*`, and `WrapMode*` string constants are not needed by production code. `Waveform*` constants still have a production caller in scene lookup generation, so handle those separately.

## Header Surface Cleanup

- Trim unused includes from `BackgroundMode.h`, `BlendMode.h`, and `WrapMode.h`.
- Remove `LumaLinkJson.h` from `BlendMode.h` and `WrapMode.h` unless new codec declarations are intentionally moved there. Those headers currently define mappings only.
- Remove unnecessary cross-includes such as `BackgroundMode.h` from `BlendMode.h` and `WrapMode.h`.

## Suggested Order

- Delete the clearly test-only or unused entry points first.
- Rebuild native tests after each small helper removal to confirm there is no hidden runtime dependency.
- After the easy removals, collapse duplicate enum-string sources so the dynamic parameter path and JSON codecs read from one definition.