# Power Limiting / ABL — WLED Reference and LumaLink Mapping

This document keeps a concise reference of WLED's ABL behavior and maps it to LumaLink's current LumaWave-based design.

---

## WLED Reference (legacy model)

Source reference: `wled00/FX_fcn.cpp` (`WS2812FX::estimateCurrentAndLimitBri()`), called from `WS2812FX::show()`.

High-level WLED behavior:

- Computes a frame-level power estimate from rendered pixel data.
- Applies a temporary immediate brightness clamp (`setBrightness(..., immediate=true)`) to avoid current overshoot on the current frame.
- Sets deferred brightness (`immediate=false`) for the next frame.
- Adds controller and standby overhead into estimated milliamps.

This model depends on WLED-specific bus internals and the `setBrightness(immediate)` call chain.

---

## LumaLink + LumaWave Model (current target)

LumaLink should implement power limiting through LumaWave's shader pipeline, not through a WLED-style immediate brightness API.

Relevant LumaWave primitives:

- `IPixelBus<Color>` / `PixelBus<Color>` as the bus contract.
- Per-strand composition: `IProtocol<Color>` + `ITransport` + optional `IShader<Color>`.
- `CurrentLimiterShader<Color>` for current estimation and scaling.

### Per-frame flow in LumaLink

```
RenderPipeline
     └─ writes pixels into output pixel buffer
     └─ OutputManager::show()
       └─ IPixelBus<Color>::show()
            └─ PixelBus<Color>::show()
                 └─ for each strand:
                      1) check transport readiness
                      2) copy/apply optional shader (CurrentLimiterShader)
                      3) protocol encodes to wire bytes
                      4) transport transmits bytes
```

Because shader application happens during `show()`, limiting naturally applies to the current frame before bytes are emitted. There is no separate `immediate=true` post-adjustment path.

---

## CurrentLimiterShader Settings Mapping

Use `CurrentLimiterShaderSettings<Color>` to model ABL-style behavior:

- `maxMilliamps`: total PSU budget (`0` disables limiting).
- `milliampsPerChannel`: per-channel draw model (R/G/B/W/C).
- `controllerMilliamps`: reserved controller overhead.
- `standbyMilliampsPerPixel`: static per-pixel overhead.
- `rgbwDerating`: optional RGBW derating (`* 3 / 4` behavior for 4+ channel flows).

The shader computes estimated draw, scales channels uniformly if needed, and records `lastEstimatedMilliamps()` for telemetry.

---

## Design Notes for LumaLink

- Power limiting remains an estimate, not a physical current measurement.
- Exclusion of outputs is structural: only outputs/strands that attach `CurrentLimiterShader` are limited.
- No WLED-only call paths should be documented for LumaLink (`BusDigital::setBrightness(..., immediate)`, `PolyBus`, `EXCLUDE_FROM_ABL`, etc.).
- If LumaLink adds non-addressable outputs (for example relay/network/HUB-style), those should either:
  - have their own limiter model, or
  - be explicitly marked out-of-scope for ABL accounting in LumaLink docs/config.

---

## Migration Summary (WLED → LumaLink)

- Replace global output brightness clamping with per-output/per-strand shader limiting.
- Replace immediate/deferred brightness dual writes with one frame-stage limiter pass in `show()`.
- Replace WLED-specific bus exclusion macros with explicit limiter attachment policy.

