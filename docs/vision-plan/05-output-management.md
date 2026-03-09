# PicoLED — Output Management (LumaWave-Centered)

This document defines PicoLED's output-management architecture for the LumaWave runtime model.

Scope:

- Addressable strip outputs built on `lw::IPixelBus<Color>`.
- Clear separation between addressable strip outputs and non-addressable light outputs.
- Output configuration loading, validation, allocation, lifecycle, and runtime telemetry.
- Integration points with rendering (`RenderPipeline`) and hardware ownership (`HardwareManager`).

Color policy:

- PicoLED uses a project color alias: `using Color = lw::Color`.
- Build flags set LumaWave defaults so `lw::Color` resolves to `lw::Rgbcw16Color`.
- Output surfaces expose `span<Color>` for addressable writes.
- LumaWave protocol descriptors perform narrowing/remapping to wire formats (`RGB`, `RGBW`, etc.) as needed.
- PicoLED does not pre-narrow to per-strip component widths before handing data to LumaWave.

Required compile flags (PlatformIO `build_flags`):

- `-D LW_COLOR_MINIMUM_COMPONENT_COUNT=5`
- `-D LW_COLOR_MINIMUM_COMPONENT_SIZE=16`

These flags follow the LumaWave guidance in `C:\ode\NpbNext\docs\usage\compilation-flags.md`.

Non-goals:

- Reproducing WLED's integer bus-type table, macros, or NeoPixelBus-specific call paths.
- Defining effect logic (covered in `06-rendering-and-effects.md`).

---

## Core Design

### 1. OutputManager owns logical outputs, not protocol internals

`OutputManager` owns a list of configured outputs. Each addressable output wraps one LumaWave `IPixelBus<Color>` instance plus metadata needed by PicoLED.

To normalize access across output kinds while preserving the preferred span-based write model, PicoLED should introduce a local wrapper interface above LumaWave:

```cpp
using Color = lw::Color;

class IOutputSurface
{
public:
		virtual ~IOutputSurface() = default;

		virtual std::string_view key() const = 0;
		virtual bool isAddressable() const = 0;

		/// Addressable outputs return writable pixels.
		/// Non-addressable outputs return an empty span.
		virtual span<Color> pixels() = 0;
		virtual span<const Color> pixels() const = 0;

		virtual bool isReadyToUpdate() const = 0;
		virtual void show() = 0;
};
```

This keeps LumaWave untouched while giving PicoLED one normalized output surface contract.

```cpp
struct OutputRuntime
{
		std::string key;
		uint16_t start = 0;
		uint16_t length = 0;

		std::unique_ptr<IOutputSurface> output;

		bool enabled = true;
		bool ready = false;
};
```

`OutputManager` responsibilities:

- Build/rebuild outputs from persisted hardware configuration.
- Validate pin/protocol combinations before claiming hardware resources.
- Provide safe render-time output-surface access by key/index.
- Call `show()` on active output surfaces from the render task only.
- Expose diagnostics (`ready`, estimated mA, dropped frames, transport stalls).

Output classes must remain explicit:

- **AddressableStrip**: pixel-addressable surface, segment/effect/palette capable.
- **NonAddressableLight**: single logical light endpoint (on/off, brightness, CCT, RGBW value), no pixel index space.

Wrapper mapping:

- `AddressableStripOutputSurface` adapts `lw::IPixelBus<Color>` and forwards `pixels()` to LumaWave's pixel span.
- `NonAddressableLightOutputSurface` adapts scalar/channel endpoints and intentionally returns an empty pixel span.

Do not coerce `NonAddressableLight` into a `length=1` addressable strip. That shortcut caused UI/API ambiguity in WLED-derived models and should be treated as a design anti-pattern.

### 2. LumaWave owns encoding + transport

PicoLED does not duplicate protocol logic. It uses LumaWave's stack:

- `IProtocol<Color>`: color span → wire-byte span.
- `ITransport`: wire-byte transmission (RP2040 PIO/SPI/UART, etc.).
- `IShader<Color>`: optional per-frame transforms (gamma/current limit/white balance).

In PicoLED docs/code, treat those internal generic seams as `Color`-bound (`lw::Color` configured to `Rgbcw16` via flags above).

This preserves one clean seam: PicoLED configures and schedules strip/light outputs; LumaWave performs protocol and transport work.

### 3. Readiness-aware frame push

Before transmit, render flow respects `isReadyToUpdate()` to avoid overlap with in-flight DMA/PIO transfers.

---

## Configuration Model (Source of Truth)

Output configuration is defined by [data/config/hardware.schema.json](../../data/config/hardware.schema.json).

Top-level shape:

```json
{
	"outputs": [
		{
			"key": "main",
			"type": "Ws2812x",
			"length": 300,
			"pin": 2,
			"colorOrder": "GRB",
			"frequencyKHz": 800,
			"pioUnit": 1
		}
	]
}
```

Key fields:

- `key`: unique output identifier.
- `type`: logical protocol family (`Ws2812x`, `Tm1814`, `DotStar`, `Ws2801`, etc.).
- `length`: logical pixel length.
- `pin` or `pins`: one-wire uses `pin`; two-wire uses `pins: [data, clock]`.
- `colorOrder`: validated per output type.
- `frequencyKHz`: transport/protocol timing selection.
- `reversed`, `invertedOutput`, `gammaMethod`, `invertGamma`, `autoWhiteLevel`, `pioUnit`.

Validation rules are schema-enforced first, then hardware-enforced by `OutputManager` and `HardwareManager`.

When non-addressable outputs are introduced in schema, they should be represented as a distinct object kind (for example `"kind": "nonAddressableLight"`) rather than overloading strip fields (`length`, `colorOrder`, pixel indexing).

---

## Descriptor Mapping Strategy

PicoLED maps each configured addressable output into a LumaWave descriptor + transport pair.

Examples:

- `Ws2812x` + `pin` → `Ws2812` protocol descriptor + RP2040 SPI/PIO transport.
- `Tm1814` + fixed `WRGB` order → `Tm1814` descriptor + RP2040 SPI/PIO transport.
- `DotStar` + `pins[2]` + `frequencyKHz` → `APA102`-class descriptor + RP2040 SPI/PIO clocked transport.

Selection policy:

1. Choose protocol descriptor from `type` and validated settings.
2. Choose transport from pin model (one-wire/two-wire) and platform capabilities.
3. Compose optional shader chain (`Gamma`, `CurrentLimiter`, `WhiteBalance`) from config.
4. Construct final `IPixelBus<Color>` instance and call `begin()`.
5. Wrap the strip output in `AddressableStripOutputSurface` and register it in `OutputManager`.

---

## Lifecycle

### Boot

1. Load `hardware.json` via `ConfigurationManager`.
2. Validate against schema.
3. Build output runtimes and claim resources through `HardwareManager`.
4. Initialize each output surface.

### Reconfigure

`OutputManager::reconfigure(...)` performs a diff:

- Unchanged output entries remain live.
- Changed entries are rebuilt atomically.
- Removed entries are shut down and resources released.
- New entries are created and initialized.

Reconfigure is serialized against render-time `show()` calls with a dedicated output mutex.

### Render-time

- Render writes colors into each addressable output surface `pixels()`.
- Render stage invokes `OutputManager::show()` once per frame.
- `OutputManager` calls `output->show()` only for enabled, ready outputs.

---

## Global Pixel Addressing

PicoLED keeps a global logical LED space for segments. `OutputManager` owns the mapping between global ranges and the corresponding LumaWave `PixelView` windows/chunks needed to render those ranges.

This section applies only to `AddressableStrip` outputs.

Mapping invariant:

- For an addressable strip output `S` with `[start, start + length)`, global index `g` maps to local `g - start`.

Implementation preference:

- Build mapping tables at configure/reconfigure time.
- Use LumaWave `PixelView::slice(...)` and aggregate/composite chunk composition for render-time access.
- Avoid a PicoLED hot-path per-pixel resolver when a precomputed view/window can be used instead.

If outputs overlap, policy is explicit and deterministic (default: last-writer-wins during composition). Overlap should be warned in diagnostics.

---

## Use Case: Aggregate Multiple Strips into One Logical Output

### Scenario

A user has four separate physical strips (for example: shelf-left, shelf-right, desk-back, monitor-back) but wants them to behave as one logical lighting zone in UI and effects.

### Desired behavior

- Expose one logical output key (for example `"ambient"`) instead of four independent strip controls.
- Run one segment/effect assignment across the combined pixel length.
- Preserve per-member hardware details (pins, timing, protocol) internally.
- Keep deterministic pixel ordering across members.

### Design approach

`OutputManager` should support an aggregate output entry that references multiple addressable members and presents one logical `IOutputSurface` surface to the render path.

Conceptually:

1. Member outputs are created and validated normally.
2. Aggregate output builds a composed addressable surface over members (linear by default; tiled topology optional).
3. Segment mapping targets the aggregate output key; per-member routing is internal.

### Example conceptual config shape

```json
{
	"key": "ambient",
	"kind": "aggregateAddressable",
	"members": ["shelf-left", "shelf-right", "desk-back", "monitor-back"],
	"topology": "linear"
}
```

Notes:

- This is an output-model use case, not a non-addressable-light use case.
- Non-addressable lights remain separate (`NonAddressableLight`) and are not aggregate pixel surfaces.
- UI should treat aggregate addressable outputs as one strip-like zone (effects/palettes/segments) while hiding member complexity by default.

---

## Resource and Performance Constraints

RP2040/Pico2W constraints to enforce:

- PIO state machines are finite (8 total across both PIO blocks).
- DMA channels are finite and shared.
- LumaWave color/protocol buffers are the dominant SRAM cost.

OutputManager must fail safe on over-allocation:

- Reject invalid or impossible output configs.
- Keep existing running outputs alive if a hot-reload attempt fails.
- Surface actionable error details to logs/API.

---

## Telemetry and Diagnostics

Expose per-output runtime diagnostics for API/UI:

- `key`, `type`, `length`, transport kind, pin assignment.
- `ready` / stalled state.
- Frame counters (`framesPushed`, `framesSkippedNotReady`).
- Optional limiter telemetry (last estimated mA) when `CurrentLimiterShader` is attached.

UI/API shape should expose output class explicitly so clients can render the correct controls:

- Addressable outputs: segments, palettes, effects, pixel count.
- Non-addressable outputs: channel controls (power/brightness/CCT/color) without segment/effect UI.

---

## Concurrency Rules

- Render task is the only caller of `OutputManager::show()`.
- Reconfigure path acquires output-structure mutex; render path may only read immutable output list snapshot.
- Non-render tasks never mutate pixel buffers directly.

---

## Migration Notes (from NeoPixelBus-era thinking)

- Do not model outputs as WLED integer type IDs.
- Do not depend on `PolyBus`-style immediate brightness mutations.
- Treat brightness/gamma/power limiting as shader stages where possible.
- Keep protocol and transport details inside LumaWave interfaces.

The design center is now `IPixelBus<Color>` orchestration and configuration-driven composition.
