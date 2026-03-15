# PicoLED — Palette Catalog And Storage

This document defines the palette definition and palette storage model that will replace the current flat `data/config/palettes.json` file.

The goal is to align PicoLED's palette persistence model with the LumaWave palette subsystem under `C:/ode/NpbNext/src/colors/palette/` instead of carrying forward the old WLED-style `name -> stop-string` map, while keeping the persisted catalog fully PicoLED-owned.

Implementation note:

- PicoLED may model itself on LumaWave palette internals, but PicoLED public headers should avoid exposing LumaWave types when practical.
- Internal LumaWave paths mentioned in this document are valid reference material, and private implementation files may include the narrow LumaWave headers they require.

---

## Design Goals

- Support both fixed-stop palettes and parameterized generator-based palettes.
- Keep persisted palette definitions small and human-editable.
- Separate immutable shipped defaults from the mutable active palette set.
- Give every palette stable application metadata: identifier, display name, and sort order.
- Keep persisted palette identifiers and definitions stable even if LumaWave changes its built-in registry.
- Keep wrap/blend/sampling policy outside palette definition files; those are palette usage concerns, not intrinsic palette content.

---

## LumaWave Model Summary

LumaWave palette support is split into two major concepts:

1. Static palettes

- Represented as ordered `PaletteStop<TColor>` sequences.
- A palette is fundamentally just stop data: `index + color`.
- Built-in named palettes already exist in `colors/palette/defaults/DefaultPalettes.h`.

2. Generator-backed palettes

- Exposed as generator classes that rebuild stop sequences over time.
- Current generator types visible in LumaWave:
  - `RainbowPaletteGenerator`
  - `RandomSmoothPaletteGenerator`
  - `RandomCyclePaletteGenerator`

Important distinction:

- Wrap mode, nearest-vs-linear blend policy, and sampling transitions are runtime sampling concerns defined in `Sampling.h`, `WrapModes.h`, and `Blends.h`.
- They should not be treated as intrinsic persisted palette-definition properties.

---

## Two-File Storage Model

PicoLED should use two palette config files:

1. `default-palettes.json`

- Shipped in the firmware filesystem image.
- Treated as build-time defaults.
- Never overwritten at runtime.
- Contains the default concrete palette definitions shipped by PicoLED.

2. `palettes.json`

- Mutable runtime file.
- Represents the active palette catalog for the app.
- Created on first boot from defaults if missing.
- Contains the concrete active palette definitions used by the app at runtime.

This split gives PicoLED a stable, firmware-owned default catalog while still allowing the user to reorder, add, remove, or customize the active set without losing changes on every boot.

---

## Core Palette Definition Shape

Every concrete palette definition must include these fields:

- `id`: short stable string identifier
- `displayName`: human-readable display name
- `sortOrder`: floating-point ordering key
- `source`: source descriptor for the palette content

Recommended identifier rules:

- lowercase kebab-case
- unique within the active catalog
- stable over time once shipped

Example:

```json
{
  "id": "sunset",
  "displayName": "Sunset",
  "sortOrder": 100.0,
  "source": {
    "stops": "0,780000|22,B31600|51,FF6800|85,A71612|135,640067|198,100082|255,0000A0"
  }
}
```

---

## Palette Source Shapes

PicoLED should support two source shapes.

### 1. Stop-Based Source

Use this for custom fixed palettes defined by explicit stops.

```json
{
  "stops": "0,780000|22,B31600|51,FF6800|85,A71612|135,640067|198,100082|255,0000A0"
}
```

Stop string rules:

- Stop list separator: `|`
- Stop format: `index,color`
- Index range: `0..255`
- Colors encoded as uppercase or lowercase hex with no prefix

Recommended supported color encodings:

- `RRGGBB`
- `RRGGBBWW`
- `RRGGBBWWCC`

Persistence recommendation:

- Store stop colors in compact 8-bit-per-channel hex form.
- Expand them to PicoLED's internal `lw::Rgbcw16Color` representation during load.

This keeps files compact without changing the internal rendering/output policy.

### 2. Generator-Based Source

Use this for dynamic palettes defined by a generator type plus parameters.

```json
{
  "generatorId": "lw.random-smooth",
  "params": {
    "stopCount": 8,
    "seed": 3237998097,
    "progressStep": 12
  }
}
```

The generator source must always include:

- `generatorId`: stable PicoLED generator identifier
- `params`: generator parameter object

Discrimination rule:

- A source object containing `stops` is a fixed-stop palette.
- A source object containing `generatorId` is a generator-based palette.
- A valid source object must contain exactly one of those shapes.

---

## Generator Registry

PicoLED should define a stable generator registry independent of C++ type names.

Recommended initial generator identifiers:

- `lw.rainbow`
- `lw.temporal-rainbow`
- `lw.random-smooth`
- `lw.random-cycle`

### `lw.rainbow`

Maps to `RainbowPaletteGenerator`.

Recommended params:

- `stopCount`: integer, default `16`
- `saturation`: float in `0.0..1.0`, default `1.0`
- `brightness`: float in `0.0..1.0`, default `1.0`
- `hueOffset`: integer in `0..255`, default `0`

Example:

```json
{
  "generatorId": "lw.rainbow",
  "params": {
    "stopCount": 16,
    "saturation": 0.75,
    "brightness": 1.0,
    "hueOffset": 0
  }
}
```

### `lw.random-smooth`

Maps to `RandomSmoothPaletteGenerator`.

Recommended params:

- `stopCount`: integer, default `8`
- `seed`: uint32, default implementation-specific
- `progressStep`: integer in `1..255`, default `12`, generator-local progress applied on each palette update

### `lw.temporal-rainbow`

Maps to `TemporalRainbowPaletteGenerator`.

Recommended params:

- `stopCount`: integer, default `16`
- `saturation`: float in `0.0..1.0`, default `1.0`
- `brightness`: float in `0.0..1.0`, default `1.0`
- `hueOffset`: integer in `0..255`, default `0`
- `stepIndex`: uint32, default `0`

Example:

```json
{
  "generatorId": "lw.temporal-rainbow",
  "params": {
    "stepIndex": 3
  }
}
```

### `lw.random-cycle`

Maps to `RandomCyclePaletteGenerator`.

Recommended params:

- `stopCount`: integer, default `8`
- `seed`: uint32, default implementation-specific
- `cycleStep`: integer in `1..255`, default `8`, generator-local cycle delta applied on each palette update

Palette animation cadence is effect-owned rather than palette-owned. Effects that consume a palette expose a
shared `palette_step` parameter; palette source objects should only contain generator settings that belong to the
generator itself.

---

## `default-palettes.json`

Purpose:

- Declares the shipped default palette catalog.
- Serves as the immutable baseline installed with firmware.

Recommended shape:

```json
{
  "$schema": "./default-palettes.schema.json",
  "version": 1,
  "palettes": [
    {
      "id": "party",
      "displayName": "Party",
      "sortOrder": 10.0,
      "source": {
        "stops": "0,5500AB|17,84007C|34,B5004B|51,E5001B|68,E81700|85,B84700|102,AB7700|119,ABAB00|136,AB5500|153,DD2200|170,F2000E|187,C2003E|204,8F0071|221,5F00A1|238,2F00D0|255,0007F9"
      }
    },
    {
      "id": "sunset",
      "displayName": "Sunset",
      "sortOrder": 20.0,
      "source": {
        "stops": "0,780000|22,B31600|51,FF6800|85,A71612|135,640067|198,100082|255,0000A0"
      }
    },
    {
      "id": "rainbow-soft",
      "displayName": "Rainbow Soft",
      "sortOrder": 30.0,
      "source": {
        "generatorId": "lw.rainbow",
        "params": {
          "stopCount": 16,
          "saturation": 0.65,
          "brightness": 1.0,
          "hueOffset": 0
        }
      }
    }
  ]
}
```

Rules:

- This file is never rewritten by the device.
- Firmware updates may replace it.
- It should contain the concrete default palette definitions shipped by PicoLED, including fixed-stop palettes and shipped generator presets.

---

## `palettes.json`

Purpose:

- Stores the active palette set for the app.
- Controls what the app actually exposes to effects, UI, and APIs.
- Supports user additions, removals, and reordering without mutating firmware-owned defaults.

Recommended shape:

```json
{
  "$schema": "./palettes.schema.json",
  "version": 1,
  "palettes": [
    {
      "id": "party",
      "displayName": "Party",
      "sortOrder": 10.0,
      "source": {
        "stops": "0,5500AB|17,84007C|34,B5004B|51,E5001B|68,E81700|85,B84700|102,AB7700|119,ABAB00|136,AB5500|153,DD2200|170,F2000E|187,C2003E|204,8F0071|221,5F00A1|238,2F00D0|255,0007F9"
      }
    },
    {
      "id": "desk-warm",
      "displayName": "Desk Warm",
      "sortOrder": 250.0,
      "source": {
        "stops": "0,180C00|96,9C3A00|180,FFB040|255,FFF2D0"
      }
    }
  ]
}
```

Boot behavior:

1. Load `default-palettes.json`.
2. Load `palettes.json` if it exists.
3. If `palettes.json` is missing, initialize it by copying the default palette definitions.
4. Allow modules to contribute additional palette definitions during startup-only initialization phases.
5. Validate all palette entries.
6. Sort final active catalog by `sortOrder`, then `displayName`, then `id`.

Failure behavior:

- If a palette entry is invalid, skip it and emit a diagnostics event.
- Never overwrite `default-palettes.json` during recovery.
- Module-contributed palettes are a startup-only extension seam; adapters do not mutate the active catalog after initialization completes.

---

## Runtime Ownership Model

PicoLED should separate persisted palette definitions from resolved runtime palette sources.

Suggested conceptual layers:

- `PaletteDefinition`
  - metadata + source descriptor
- `PaletteSourceDefinition`
  - either `stops` or `generatorId + params`
- `PaletteCatalog`
  - default palette definitions + active palette catalog
- `PaletteRegistry`
  - resolves `generatorId`
- `ResolvedPaletteSource`
  - static stop palette or live generator instance
- `PaletteCatalogStore`
  - exposes resolved active palettes to rendering, UI, and control APIs

This separation keeps the file format stable even if internal C++ construction paths evolve.

---

## Explicit Non-Goals For Palette Definition Files

The following do not belong in `default-palettes.json` or `palettes.json` as core palette-definition fields:

- wrap mode
- blend mode
- nearest tie-break policy
- per-effect palette blend policy
- transition duration between palettes

Reason:

- These are palette usage and sampling concerns, not palette identity/content concerns.
- They belong in segment/effect/runtime config, not in the palette definition catalog.

---

## Migration From Current `palettes.json`

Current state:

- The existing file is a flat map from display name to stop-string.
- Many of those entries correspond to palettes that also exist in LumaWave built-ins, but PicoLED should persist its own concrete definitions instead of referencing external names.

Migration guidance:

1. Convert existing shipped defaults into concrete `default-palettes.json` entries using either `source.stops` or `source.generatorId + source.params`.
2. Convert truly custom gradients to stop-based source objects using the same compact stop-string encoding.
3. Add generator presets explicitly using generator-based source objects.
4. Initialize `palettes.json` as a full concrete copy of the defaults, then allow runtime edits on that active catalog.

---

