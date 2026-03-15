# PicoLED — Palette Catalog And Storage

This document defines the current palette model used by PicoLED after the palette-runtime simplification.

## Design Summary

- PicoLED does not persist a mutable palette catalog.
- `PaletteCatalogStore` owns the startup catalog in RAM.
- The startup catalog is seeded by built-in registrations and optional module registrations during kernel startup.
- Runtime palette creation is centralized in `PaletteCatalogStore::createPalette(...)`.
- `PaletteSourceConfig` supports only two shapes: inline `stops` or catalog `paletteId`.

## Catalog Model

The control/query surface only needs lightweight catalog entries:

- `id`
- `displayName`

Those entries are exposed through `PaletteCatalogStore::palettes()` and used by palette query handlers, tests, and startup composition work.

The catalog is treated as startup-owned. After kernel/module initialization completes, adapters see a read-only palette surface.

## Palette Source Model

`PaletteSourceConfig` is the committed render-state palette selector.

Supported shapes:

1. Inline stops

```json
{
  "stops": "0,000000|255,FFFFFF"
}
```

2. Catalog selection

```json
{
  "paletteId": "aurora"
}
```

Interpretation rules:

- `stops` means parse and use that stop string directly.
- `paletteId` means resolve a registered palette factory from the startup catalog.
- Unknown `paletteId` values fall back to the registered fallback palette.

Generator ids and free-form parameter maps are no longer part of `PaletteSourceConfig`.

## Runtime Resolution

`PaletteCatalogStore::createPalette(...)` is the single runtime palette materialization seam.

Behavior:

- For `stops`, parse the stop string directly into a runtime palette.
- For `paletteId`, invoke the registered factory for that id.
- If catalog lookup fails, return the fallback palette.

This keeps render code and tests on one path instead of splitting runtime construction across separate palette-runtime helpers.

## Module Contributions

Modules may contribute palettes during kernel startup through the `PaletteModule` seam.

Each registration provides:

- `id`
- `displayName`
- `RuntimePaletteFactory`

That registration shape is intentionally small. The store does not expose generator descriptor metadata or adapter-facing mutation commands.

## Current Built-ins

The store seeds four built-in generator registrations during `begin()`:

- `lw.rainbow`
- `lw.temporal-rainbow`
- `lw.random-smooth`
- `lw.random-cycle`

Additional startup registrations are sorted by `displayName`, then `id`, for stable query output.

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

