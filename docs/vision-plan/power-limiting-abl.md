# WLED Power Limiting — Auto Brightness Limiter (ABL)

Source: `wled00/FX_fcn.cpp` (`WS2812FX::estimateCurrentAndLimitBri()`), called every frame from `WS2812FX::show()`.

---

## Configuration inputs

| Variable | JSON key | Default | Meaning |
|---|---|---|---|
| `strip.ablMilliampsMax` | `hw.led.maxpwr` | `ABL_MILLIAMPS_DEFAULT` (1500 mA) | Total PSU budget. Set to 0 to disable ABL. |
| `strip.milliampsPerLed` | `hw.led.ledma` | 55 mA | Per-LED max draw. `255` = WS2815 special model. |
| `MA_FOR_ESP` | hard-coded | 100 mA | Reserved overhead for the ESP module itself. |

ABL is **disabled** when `ablMilliampsMax < 150` or `milliampsPerLed == 0`.

---

## The algorithm (per frame)

### 1. Convert to power units (PU)

```
puPerMilliamp = 195075 / milliampsPerLed
```

Each LED can consume up to 195 075 PU (~53 mA at default). 1 mA ≈ 3 700 PU.

### 2. Calculate the power budget

```
powerBudget = (ablMilliampsMax - MA_FOR_ESP) * puPerMilliamp
powerBudget -= puPerMilliamp * physicalLedCount   // 1 mA standby per LED
```

### 3. Sum pixel power across all physical busses

- Virtual (network) and HUB75 busses are excluded via `EXCLUDE_FROM_ABL(type)`.
- For each bus, iterate every pixel: `busPowerSum += R + G + B + W`.
- **WS2815 model**: uses `max(R, G, B) * 3` instead (single dominant channel per cluster).
- **RGBW busses**: `busPowerSum *= 3 / 4` (four channels share the same ~50 mA total).
- `powerSum *= 255` — WLED's NeoPixelBus-LightGadget backend already applies brightness internally, so the sum is taken at full scale.

### 4. Scale brightness if over budget

```
scale  = powerBudget / powerSum          (float)
scaleB = clamp(scale * 255, 0, 255)      (uint8_t)
newBri = scale8(_brightness, scaleB)
```

- `busses.setBrightness(scaleB, immediate=true)` — applies the reduction to the active strip backend **right now**,
  calling `ApplyPostAdjustments()` on every pixel in the current rendered frame.
- `busses.setBrightness(newBri, immediate=false)` — sets `_bri` for the **next** frame so the driver
  applies brightness during the next render pass.

### 5. If within budget

```
busses.setBrightness(_brightness, false)   // restore full user brightness for next frame
```

### 6. Report `currentMilliamps`

```
currentMilliamps = (powerSum0 * scaleB) / puPerMilliamp
currentMilliamps += MA_FOR_ESP + physicalLedCount   // add back overheads
```

---

## The `setBrightness` call chain

```
WS2812FX (ABL)
  └─ BusManager::setBrightness(b, immediate)
       └─ Bus::setBrightness(b)              ← base: stores _bri
       └─ BusDigital::setBrightness(b, imm)
            └─ PolyBus::setBrightness(...)
                 └─ NeoPixelBus::SetLuminance(b)
                    [if immediate] ::ApplyPostAdjustments()   ← flushes immediately to current frame
       └─ BusHub75Matrix::setBrightness(b, imm)
            └─ MatrixPanel_I2S_DMA::setBrightness(b)
```

The `immediate=true` path exists specifically for ABL mid-frame correction. It is deliberately marked
inefficient because it forces a per-pixel recalculation, but it is necessary to prevent an over-bright
flash on the current frame before the new budget takes effect next frame.

---

## Notes

- ABL is an **estimate**, not a measurement. It is not guaranteed to stay within `ablMilliampsMax`.
- `BusOnOff` and `BusNetwork` ignore `_bri` entirely (`getPixelColorRestored` bypasses scaling).
- `BusHub75Matrix` uses `MatrixPanel_I2S_DMA::setBrightness()` directly rather than the addressable-strip backend.
- The `EXCLUDE_FROM_ABL` macro (defined in `const.h`) skips virtual and HUB75 busses from the power sum:

```cpp
#define EXCLUDE_FROM_ABL(t)  ( IS_VIRTUAL(t) || ( (t) >= (TYPE_HUB75MATRIX) && (t) < (TYPE_HUB75MATRIX + 10)))
```
