# 005 — Human-Readable Rate Parameters & Fixed-Point Precision Upgrade

## Goal

1. Replace the abstract internal-rate numbers exposed to the user with **seconds-per-cycle** values.
2. Tighten per-effect UI ranges to the perceptually useful band.
3. Upgrade the internal fixed-point accumulator from Q5 (5 fractional bits) to Q10 (10 fractional bits) for finer rate precision.

The fixed global tick system is unchanged. Only the input-mapping layer and the internal rate precision are affected.

---

## Background

### Why the Current Model Is Hard to Tune

Every rate parameter today is a raw number that maps to an internal Q5 fixed-point phase advance per tick. The relationship between that number and the resulting cycle time is:

```
cycle_seconds = 65536 / (rate × ticks_per_second)
```

where `ticks_per_second = 1000 / millisecondsPerTick`.

This creates an inverse-proportional curve: the bottom third of a 0–3000 slider covers 36 minutes down to 22 seconds, while the perceptually useful 1–10 second range occupies a narrow sliver. Different effects also expose wildly different max values (100, 500, 3000, 5000) with no shared mental model for "what does 500 mean."

### Why Q5 Resolution Is Insufficient

The Q5 format uses 5 fractional bits (scale factor of 32). This creates two concrete problems:

**Coarse sub-integer rate granularity.** Between any two integer rates there are only 31 intermediate Q5 values. For slow animations where the effective rate is small (e.g., rate ≈ 18 for a 120-second cycle), the Q5 quantization creates non-uniform per-tick phase stepping patterns — the phase advances by N on some ticks and N+1 on others in a short repeating beat. This is visible as micro-stuttering on smooth palette gradients and waveform envelopes.

**Limited schedule-hint precision for slow rates.** `computeRateBasedScheduleHint` uses the Q magnitude to decide how many ticks to skip between renders. With Q5 the sub-1 path only distinguishes 31 different skip intervals — a coarse staircase that either renders too often (wasting CPU) or too rarely (dropping visible transitions).

Upgrading to Q10 (10 fractional bits, scale factor 1024) provides 32× finer granularity at negligible cost: all intermediate math already uses `int64_t`, and the `rendering_rate_t` (`int32_t`) headroom is more than sufficient. The uint16_t phase output is unchanged — the improvement is in accumulation precision and schedule-hint smoothness.

| Property | Q5 (current) | Q10 (proposed) |
|----------|-------------|----------------|
| Fractional bits | 5 | 10 |
| Scale factor | 32 | 1024 |
| Sub-integer steps between 0 and 1 | 31 | 1023 |
| Min non-zero rate | 1/32 ≈ 0.031 | 1/1024 ≈ 0.001 |
| Longest representable cycle @ 30 FPS | ~36 min | ~19 hours |
| Max integer rate before `int32_t` overflow | ~67 million | ~2 million |
| Phase output | uint16_t (unchanged) | uint16_t (unchanged) |

The max-integer-rate reduction is irrelevant in practice: the seconds-based input system produces rates well below 100,000 even at the fastest settings.

---

## Design

### New User-Facing Unit: Seconds Per Cycle

All rate parameters switch to accept **seconds per cycle** (`float`, ≥ 0). The backend conversion to the internal Q-rate is:

```
ticks_per_second = 1000 / context.millisecondsPerTick
rate = 65536 / (desired_seconds × ticks_per_second)
rateQ = round(rate × QScale)
```

Using `millisecondsPerTick` from `EffectRenderingContext` keeps the math correct regardless of actual tick rate.

A value of `0` (or near-zero below a minimum threshold) means **frozen** (rate = 0, no animation).

### Per-Effect Ranges and Defaults

Each effect gets a tight, perceptually meaningful range expressed in seconds:

| Parameter | Effect(s) | Default (sec) | Min (sec) | Max (sec) | Notes |
|-----------|-----------|---------------|-----------|-----------|-------|
| `scroll_rate` | FillEffect | 10.0 | 0.5 | 120.0 | Ambient palette scroll |
| `scroll_rate` | ColorLoopEffect | 6.0 | 0.5 | 60.0 | Full-field hue rotation |
| `travel_rate` | WipeTravelEffect | 2.0 | 0.25 | 30.0 | Seam sweep across segment |
| `cycle_rate` | IntensityInTimeOverlay | 4.0 | 0.25 | 60.0 | Breathing / pulse |
| `drift_rate` | IntensityInSpaceOverlay | 8.0 | 0.5 | 120.0 | Spatial waveform drift |
| `cycle_rate` | FlickerOverlay | 1.0 | 0.1 | 10.0 | Flicker envelope cycle |
| `churn_rate` | SparkleOverlay | 0.15 | 0.02 | 5.0 | Sparkle bucket turnover |

> These ranges and defaults are starting points. They may be adjusted after hands-on tuning.

### Internal Constants Update

Each effect's `Default*Rate` constant changes from an abstract integer to a seconds value. The constant is converted to the internal Q-rate at apply-time, not at compile time, because the conversion depends on the runtime `millisecondsPerTick`.

---

## Implementation Plan

### Current Follow-Up Notes

- Update all legacy rate math tests before re-enabling the consolidated `test_a4_rate_fixed_point` suite. Those assertions still encode the pre-migration Q5 / raw-rate behavior and need to be replaced with expectations that match the current human-readable duration input model and Q10 precision.
- Remove the old helper surface entirely after the migration is complete. The legacy `rateToQ5`, `floatToRateQ5`, `rateQ5Magnitude`, `RateQ5Scale`, and `RateQ5FractionalBits` path should not survive once callers and tests are fully moved onto `FixedQ` / `rendering_rate_t`.

### Task 1 — Introduce `FixedQ` Value Type

**File:** new `src/render/effects/FixedQ.h`

The current rate model uses a bare `int32_t` alias (`rendering_rate_t`) with manual `* RateQ5Scale` construction, manual `>> RateQ5FractionalBits` decomposition, and free-function magnitude extraction. This has three concrete problems:

1. **No type safety.** Nothing prevents double-scaling (`rateToQ5(rateToQ5(x))`), passing a raw integer where a Q-scaled value is expected, or accidentally mixing formats.
2. **Scattered manual bit arithmetic.** There are 11 `* RateQ5Scale` construction sites across effect settings structs and 2 explicit right-shift decomposition sites in FlickerOverlay, each repeating the same Q-format knowledge.
3. **Precision-coupled naming.** Every symbol encodes "Q5" — changing precision requires a codebase-wide rename rather than changing one typedef.

A thin value type resolves all three:

```cpp
template <size_t IntegerBits, size_t FractionalBits, typename TUnderlying = int32_t>
struct FixedQ
{
    TUnderlying raw{};

    static constexpr size_t kFractionalBits = FractionalBits;
    static constexpr size_t kIntegerBits = IntegerBits;
    static constexpr TUnderlying kScale = TUnderlying{1} << FractionalBits;

    // Construction
    static constexpr FixedQ fromRaw(TUnderlying rawValue);
    static constexpr FixedQ fromInteger(TUnderlying integerValue);  // replaces rateToQ5
    static FixedQ fromFloat(float floatValue);                      // replaces floatToRateQ5

    // Decomposition
    [[nodiscard]] constexpr TUnderlying integerPart() const;        // >> kFractionalBits
    [[nodiscard]] constexpr TUnderlying fractionalPart() const;     // & ((1 << kFractionalBits) - 1)
    [[nodiscard]] constexpr int64_t magnitude() const;              // replaces rateQ5Magnitude

    // FixedQ ↔ FixedQ comparison (defaulted, compares raw)
    constexpr auto operator<=>(const FixedQ&) const = default;
    constexpr bool operator==(const FixedQ&) const = default;

    // FixedQ ↔ integral comparison  (e.g., rate == 0, rate < 10)
    // Converts the integral operand to FixedQ via fromInteger, then compares raw values.
    constexpr bool operator==(std::integral auto rhs) const;
    constexpr auto operator<=>(std::integral auto rhs) const;

    // FixedQ ↔ float comparison  (e.g., rate == 0.0f, rate > 1.5f)
    // Converts the float operand to FixedQ via fromFloat, then compares raw values.
    bool operator==(float rhs) const;
    auto operator<=>(float rhs) const;       // returns std::strong_ordering

    // Arithmetic: FixedQ ↔ FixedQ
    constexpr FixedQ operator+(FixedQ rhs) const;   // raw + raw (same format, no shift)
    constexpr FixedQ operator-(FixedQ rhs) const;   // raw - raw
    constexpr FixedQ operator-() const;              // unary negate

    // Arithmetic: FixedQ ↔ integral scalar  (e.g., rate * 3)
    // Multiplies/divides the raw value directly — the integral operand is treated as
    // a dimensionless scalar, NOT converted to fixed-point first.
    constexpr FixedQ operator*(std::integral auto rhs) const;
    constexpr FixedQ operator/(std::integral auto rhs) const;

    // Compound assignment
    constexpr FixedQ& operator+=(FixedQ rhs);
    constexpr FixedQ& operator-=(FixedQ rhs);
    constexpr FixedQ& operator*=(std::integral auto rhs);
    constexpr FixedQ& operator/=(std::integral auto rhs);

    // Conversion to integral — truncates fractional bits, like (int32_t)floatValue.
    // Explicit so accidental implicit narrowing cannot happen.
    explicit constexpr operator TUnderlying() const;   // returns integerPart()

    // Conversion to float — returns the real-number value.
    explicit constexpr operator float() const;          // returns raw / (float)kScale
};
```

**Operator design notes:**
- Integral comparisons go through `fromInteger`, so `rate == 0` compares against a properly-scaled zero (which is still raw 0). `rate == 1` compares against raw `kScale`.
- Float comparisons go through `fromFloat` for the same reason.
- `FixedQ * FixedQ` is intentionally **omitted** — multiplying two Q10 values produces a Q20 result that doesn't fit the same type without an explicit format decision. The phase computation (`tickDelta * rate >> N`) uses `int64_t` intermediates and stays in free functions.
- `FixedQ * integral` scales the raw value, which is the correct operation for expressions like "rate times tick count" where the multiplier is dimensionless.
- Reversed operand forms (`0 == rate`, `3 * rate`) work automatically via C++20 rewritten candidates.
- Conversion operators are **explicit** so they require a cast — `(int32_t)(qRate * ticks)` works, but `int32_t x = qRate;` does not compile. This mirrors how `float` → `int` casts work: the truncation must be spelled out. The `(TUnderlying)` cast returns `integerPart()` (right-shift by `kFractionalBits`), so `(int32_t)(qRate * ticks)` has the same meaning as `(int32_t)(floatRate * ticks)` — multiply a real-valued quantity by a dimensionless integer, then truncate to the integer part.
- The `(float)` cast returns the real-number value (`raw / (float)kScale`), enabling interop with APIs that take `float` without exposing the raw encoding.

**Design constraints:**
- `constexpr` and trivially copyable — zero overhead over raw `int32_t`.
- `static_assert(IntegerBits + FractionalBits <= sizeof(TUnderlying) * 8)` at compile time.
- Clamping behavior in `fromInteger` / `fromFloat` matches the current `rateToQ5` / `floatToRateQ5` overflow guards.

**Typedef for the rate domain:**

```cpp
// Current Q5: FixedQ<27, 5, int32_t>  (27 integer bits + 5 fractional = 32)
using rendering_rate_t = FixedQ<27, 5, int32_t>;
```

This is the only line that changes in Task 2 when precision moves to Q10.

**Migration (pure refactor, no behavior change):**

| Current code | New code |
|-------------|----------|
| `rateToQ5(218)` | `rendering_rate_t::fromInteger(218)` |
| `floatToRateQ5(0.5f)` | `rendering_rate_t::fromFloat(0.5f)` |
| `rateQ5Magnitude(rate)` | `rate.magnitude()` |
| `rate == 0` | `rate == 0` (unchanged — now resolved by integral `operator==`) |
| `magnitude >> RateQ5FractionalBits` | `rate.integerPart()` (or `magnitude >> rendering_rate_t::kFractionalBits` in intermediate math) |
| `218 * RateQ5Scale` | `rendering_rate_t::fromInteger(218)` |
| `magnitude < RateQ5Scale` | `magnitude < rendering_rate_t::kScale` |
| `(rate * ticks) >> RateQ5FractionalBits` | `(int32_t)(rate * ticks)` |
| `(float)rawRate / RateQ5Scale` | `(float)rate` |

The free functions `computeRateIncrement`, `computeTickCyclePhaseU16`, `computeTickPalettePhaseIndex`, `computeRateBasedScheduleHint`, and `computeTickTravelBlendState` change their parameter type from `int32_t` to `rendering_rate_t` and access `.raw` where they need the underlying integer for arithmetic. Their signatures become self-documenting.

**Files affected:**

- New: `src/render/effects/FixedQ.h` — the type template
- `src/render/effects/FixedPoint.h` — remove `rateToQ5`, `floatToRateQ5`, `rateQ5Magnitude`, `RateQ5Scale`, `RateQ5FractionalBits`; update free functions to accept `FixedQ`
- `src/render/effects/ApplySettings.h` — `readRateValue` returns `rendering_rate_t` (now `FixedQ`)
- `src/render/FillEffect.h` — member default uses `rendering_rate_t::fromInteger(218)`
- `src/modules/effects_core/ColorLoopEffect.h` — same
- `src/modules/effects_core/WipeTravelEffect.h` — same
- `src/modules/effects_core/IntensityInTimeOverlay.h` — same
- `src/modules/effects_core/IntensityInSpaceOverlay.h` — same
- `src/modules/effects_core/FlickerOverlay.h` — replace 2 manual shift decompositions with `.integerPart()` / `.magnitude()`
- `src/modules/effects_core/SparkleOverlay.h` — same pattern
- `src/render/WaveformEngine.h` — same
- `src/render/effects/TravelBlendState.h` — update parameter type and comments

All unit tests update mechanically. Expected values are identical — this is a pure type-wrapper refactor.

### Task 2 — Upgrade Fixed-Point Precision from Q5 to Q10

**File:** `src/render/effects/FixedPoint.h` (or whichever header hosts the typedef)

With the `FixedQ` type in place, the precision upgrade is a single typedef change:

```cpp
// Before (Q5: 27 integer bits, 5 fractional)
using rendering_rate_t = FixedQ<27, 5, int32_t>;

// After (Q10: 22 integer bits, 10 fractional)
using rendering_rate_t = FixedQ<22, 10, int32_t>;
```

All construction, decomposition, and comparison code adapts automatically through the type's `kFractionalBits` and `kScale` constants. No other source files change.

Verify `DefaultScheduleHintDensity` still produces sensible skip windows at the new precision. The current value of 32 was tuned for Q5 at rate 218. At Q10, the same rate value would produce a `magnitude >> 10` that's 32× smaller, so the density divisor likely needs adjustment. Re-derive after Task 5 establishes the new seconds-based default rates.

**Test update:** All unit tests in `test_a4_rate_fixed_point.cpp` update expected values — scale factor is 1024, not 32. The test structure doesn't change.

### Task 2 — Add `readCycleDurationValue` Parser

**File:** `src/render/effects/ApplySettings.h`

Add a new parser function alongside the existing `readRateValue`:

```cpp
[[nodiscard]] inline std::tuple<bool, rendering_rate_t>
readCycleDurationValue(const EffectParameterValue& value, EffectRenderingContext& context)
```

- Accepts a `float` (seconds per cycle) or `int32_t` (truncated to float).
- Derives ticks per second from `context.millisecondsPerTick`.
- Computes the internal rate via `rendering_rate_t::fromFloat(65536.0f / (seconds × ticksPerSecond))`.
- Zero or negative → returns `{true, rendering_rate_t::zero()}` (frozen).
- Very small values (< ~0.01s) → clamp to a maximum sane rate to avoid overflow.
- Returns `{false, {}}` if the variant holds neither numeric type.

### Task 3 — Add `addCycleDurationValue` to `ParameterApplicatorBuilder`

**File:** `src/render/effects/DynamicSettingsApplicator.h`

Add a builder method that wires `readCycleDurationValue` the same way `addRateValue` wires `readRateValue`:

```cpp
template <typename TSetter>
ParameterApplicatorBuilder& addCycleDurationValue(std::string_view parameterId, TSetter setter)
{
    return addParsedValue<rendering_rate_t>(parameterId, &readCycleDurationValue, std::move(setter));
}
```

### Task 4 — Rename Parameter IDs (Semantic)

**File:** `src/render/effects/ApplySettings.h`

Keep the existing wire-protocol IDs (`scroll_rate`, `cycle_rate`, etc.) to avoid breaking stored presets or API callers. Rename the `displayName` in descriptors to include the unit (e.g., `"Cycle Duration (sec)"`). This avoids breaking changes while making the unit obvious.

### Task 5 — Switch Each Effect to `addCycleDurationValue`

For every effect and overlay that currently uses `addRateValue` for a rate parameter, replace with `addCycleDurationValue`. Update the default constant to a seconds value.

**Files and changes:**

| File | Current Builder Call | New Builder Call | New Default |
|------|---------------------|------------------|-------------|
| `src/render/FillEffect.h` | `.addRateValue("scroll_rate", ...)` | `.addCycleDurationValue("scroll_rate", ...)` | `10.0f` sec |
| `src/modules/effects_core/ColorLoopEffect.h` | `.addRateValue("scroll_rate", ...)` | `.addCycleDurationValue("scroll_rate", ...)` | `6.0f` sec |
| `src/modules/effects_core/WipeTravelEffect.h` | `.addRateValue("travel_rate", ...)` | `.addCycleDurationValue("travel_rate", ...)` | `2.0f` sec |
| `src/modules/effects_core/IntensityInTimeOverlay.h` | `.addRateValue("cycle_rate", ...)` | `.addCycleDurationValue("cycle_rate", ...)` | `4.0f` sec |
| `src/modules/effects_core/IntensityInSpaceOverlay.h` | `.addRateValue("drift_rate", ...)` | `.addCycleDurationValue("drift_rate", ...)` | `8.0f` sec |
| `src/modules/effects_core/FlickerOverlay.h` | `.addRateValue("cycle_rate", ...)` | `.addCycleDurationValue("cycle_rate", ...)` | `1.0f` sec |
| `src/modules/effects_core/SparkleOverlay.h` | `.addRateValue("churn_rate", ...)` | `.addCycleDurationValue("churn_rate", ...)` | `0.15f` sec |

Each effect's `DefaultPhaseRate` / `DefaultCycleRate` / `DefaultSpawnRate` constant changes from an integer rate to a `float` seconds value (e.g., `static constexpr float DefaultCycleDuration = 4.0f;`).

### Task 6 — Update `EffectParameterDescriptor` Ranges in `EffectsCoreModule.cpp`

**File:** `src/modules/effects_core/EffectsCoreModule.cpp`

Update every `make*RateParameter` factory to emit the per-effect seconds range from the table above. Change `displayName` to reflect seconds unit. Update `initialValue` to the new default seconds value.

Example:
```cpp
// Before
makeFloatNumericParameter("scroll_rate", "Scroll Rate", 218.0f, 0.0f, 3000.0f, "");

// After
makeFloatNumericParameter("scroll_rate", "Scroll Duration (sec)", 10.0f, 0.5f, 120.0f, "sec");
```

### Task 7 — Verify `computeRateBasedScheduleHint` Behavior

The schedule hint function takes `rendering_rate_t` values. After the Q10 precision change, the function reads `rendering_rate_t::kFractionalBits` and `rendering_rate_t::kScale` through the type. Verify:

- The hint values remain reasonable for the typical seconds-based default rates.
- Each effect still passes the `rendering_rate_t` (not the seconds value) to `computeRateBasedScheduleHint`.
- `DefaultScheduleHintDensity` may need adjustment — the current value of 32 was tuned for Q5 at rate 218. At Q10, the integer-part extraction in the hint function shifts by 10 instead of 5, producing smaller quotients. Re-derive after the new defaults are established.

### Task 8 — Remove or Deprecate `readRateValue` (If No Callers Remain)

If all effects switch to `readCycleDurationValue`, the old `readRateValue` parser and `addRateValue` builder method become unused. Remove them, or keep them with a deprecation comment if external modules might still use raw-rate input.

### Task 9 — Update Unit Tests

**Test files affected:**

- `test/test_native/test_a4_rate_fixed_point.cpp` — All `rateToQ5` / `floatToRateQ5` calls become `rendering_rate_t::fromInteger` / `rendering_rate_t::fromFloat`. Expected values change (scale factor is 1024, not 32). Add new tests for:
  - `FixedQ` construction, decomposition, `.magnitude()`, `.integerPart()`, `.isZero()`, and comparison operators.
  - `readCycleDurationValue(4.0f, ctx{33ms})` → verify the resulting rate produces ≈4-second cycle.
  - `readCycleDurationValue(0.0f, ctx)` → frozen (zero rate).
  - `readCycleDurationValue(0.005f, ctx)` → clamped to maximum sane rate.
- `test/test_native/test_a4_fill_effect.cpp` — Update rate construction calls.
- `test/test_native/test_a4_intensity_in_time_overlay.cpp` — Update rate construction calls.
- `test/test_native/test_a4_intensity_in_space_overlay.cpp` — Update rate construction calls.
- `test/test_native/test_a4_palette_sampling.cpp` — Update rate construction calls.
- `test/test_native/test_a4_render_pipeline.cpp` — Update rate construction calls.
- `test/test_native/test_a4_waveform_engine.cpp` — Update rate construction calls.

All existing visual-pattern assertions should continue to pass — the uint16_t phase output and cycle behavior are identical; only accumulation precision changes.

### Task 10 — Update Documentation

- Update `docs/vision-plan/12-effects-implementation-reference.md` to reflect the `FixedQ` type, seconds-based rate parameters, and Q10 precision.
- Update `docs/usage/single-segment-render-timing-contract.md` where it references `computeRateBasedScheduleHint`.
- Update `src/render/effects/TravelBlendState.h` comments that reference Q5 and `rateToQ5(218)`.
- Note the breaking change for any stored configs or API callers that previously sent raw rate values.

---

## Scope Boundaries

- The phase computation functions (`computeTickCyclePhaseU16`, `computeRateIncrement`, `computeTickPalettePhaseIndex`) keep their existing algorithms. They accept `rendering_rate_t` (now `FixedQ`) and access `.raw` for arithmetic; the shift width comes from the type's `kFractionalBits`.
- The global tick system (`millisecondsPerTick`, tick generation) is **unchanged**.
- The uint16_t phase output (0–65535 representing one full cycle) is **unchanged**.
- Fire module effects (`FireHotspotCodec.h` `DefaultPhaseRate = 128U`) should be evaluated separately if they expose rate parameters to the user.

## Breaking Changes

- Any saved presets, API callers, or msgbus messages that send raw rate integers will produce different results (the same number now means "seconds" not "internal rate"). A migration path or version check may be needed if presets are already persisted to flash.
- The old Q5-specific free functions (`rateToQ5`, `floatToRateQ5`, `rateQ5Magnitude`, etc.) are removed in favor of `FixedQ` member functions. Any out-of-tree code referencing them will need to migrate to the `rendering_rate_t::fromInteger` / `rendering_rate_t::fromFloat` / `.magnitude()` API.
