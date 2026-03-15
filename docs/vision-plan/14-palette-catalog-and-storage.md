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

## `palettes.json`

Purpose:

- Documents the generator-backed palette presets that match the currently registered built-in palette factories.
- Provides a concrete config-folder sample for generator ids and parameter shapes.
- Does not imply that PicoLED persists a mutable palette catalog today.

Recommended shape:

```json
{
  "version": 1,
  "palettes": [
    {
      "id": "lw.rainbow",
      "displayName": "Rainbow",
      "sortOrder": 10.0,
      "source": {
        "generatorId": "lw.rainbow",
        "params": {
          "stop_count": 16,
          "saturation": 255,
          "brightness": 255,
          "hue_offset": 0
        }
      }
    },
    {
      "id": "lw.random-cycle",
      "displayName": "Random Cycle",
      "sortOrder": 40.0,
      "source": {
        "generatorId": "lw.random-cycle",
        "params": {
          "stop_count": 8,
          "seed": 324508639,
          "cycle_step": 8
        }
      }
    }
  ]
}
```

Current runtime behavior:

1. `PaletteCatalogStore::begin()` registers the built-in generator-backed palettes in RAM.
2. Optional modules may contribute additional palette factories during startup.
3. Runtime palette creation resolves either inline stop strings or a registered palette id.

Implication:

- The config-folder `palettes.json` sample should mirror those built-in generator registrations rather than carrying an old fixed-stop shipped catalog.
- `default-palettes.json` is obsolete in the current model and should not be treated as a source of truth.
- The sample file does not need a separate JSON Schema file; the authoritative behavior lives in startup registration code and control contract metadata.

---

## Runtime Ownership Model

PicoLED should separate persisted palette definitions from resolved runtime palette sources.

Suggested conceptual layers:

- `PaletteDefinition`
  - metadata + source descriptor
- `PaletteSourceDefinition`
  - either `stops` or `generatorId + params`
- `PaletteCatalog`
  - startup registrations visible through queries and control surfaces
- `PaletteRegistry`
  - resolves `generatorId`
- `ResolvedPaletteSource`
  - static stop palette or live generator instance
- `PaletteCatalogStore`
  - exposes resolved active palettes to rendering, UI, and control APIs

This separation keeps the file format stable even if internal C++ construction paths evolve.

---

## Explicit Non-Goals For Palette Definition Files

The following do not belong in `palettes.json` as core palette-definition fields:

- wrap mode
- blend mode
- nearest tie-break policy
- per-effect palette blend policy
- transition duration between palettes

Reason:

- These are palette usage and sampling concerns, not palette identity/content concerns.
- They belong in segment/effect/runtime config, not in the palette definition catalog.

---

## Sample File Guidance

Current guidance for the repo sample under `data/config/`:

1. Keep `palettes.json` small and representative.
2. Prefer generator-backed entries that correspond to the built-in startup registrations.
3. Do not maintain a second shipped fixed-stop default catalog beside the runtime registration model.
4. If palette persistence returns later, document that separately instead of overloading the current generator-registration design.

---

