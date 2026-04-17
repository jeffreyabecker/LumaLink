# LumaLink — Palette Catalog And Storage

This document defines the current palette model used by LumaLink after the palette-runtime simplification.

## Design Summary

- LumaLink keeps generator-backed startup registrations and a persisted stopped-palette library as distinct layers.
- `PaletteCatalogStore` is the current owner for both the startup-visible palette catalog and the filesystem-backed stopped-palette library.
- `PaletteCatalogStore` performs palette-library filesystem I/O directly against its managed document roots rather than routing those records through `PresetValueStore`.
- The startup catalog is seeded by built-in registrations, optional module registrations during kernel startup, and lightweight stopped-palette summaries loaded from the filesystem.
- Runtime palette creation is centralized in `PaletteCatalogStore::createPalette(...)`.
- `PaletteSourceConfig` supports only two shapes: inline `stops` or catalog `paletteId`.
- Homepage palette curation is stored separately from individual palette records as an ordered document of palette ids.

## Catalog Model

The adapter-facing catalog still exposes lightweight palette entries:

- `id`
- `displayName`

Those entries are exposed through `PaletteCatalogStore::palettes()` and used by palette query handlers, tests, and startup composition work. The catalog may contain two distinct palette families:

- generator-backed startup registrations contributed by built-ins and modules,
- stopped-palette library records loaded from persisted documents under the palette library root.

Generator-backed startup registrations remain startup-owned and adapter-read-only after initialization. The stopped-palette library is manager-owned mutable state whose lightweight catalog entries load at `begin()` time, while full stopped-palette documents are read on demand for library fetches and runtime palette materialization.

## Persisted Stopped-Palette Documents

Persisted stopped palettes live under `palettes/<palette-id>` as one MessagePack document per palette.

Logical document shape:

```json
{
  "schemaVersion": 1,
  "kind": "stopped-palette",
  "id": "wled-50-aurora",
  "displayName": "WLED Aurora",
  "stops": "0,01052D|64,00C817|128,00FF00|170,00F32D|200,008707|255,01052D"
}
```

Field rules:

- `schemaVersion`: required integer document version for migration and validation.
- `kind`: required discriminator; current value is `stopped-palette`.
- `id`: required stable library identifier; also matches the persisted file name.
- `displayName`: required human-facing name.
- `stops`: required full stop-string payload accepted by the existing render-state contract.

Ownership rules:

- `PaletteCatalogStore` owns loading, validation, normalization, migration, caching, insert, update, and delete behavior for these records.
- Adapters and tools may author candidate payloads for `PaletteCatalogStore`, but they do not own the persisted document contract.
- Module-contributed generator registrations do not persist through this format and are never mutated through stopped-palette CRUD.

## Homepage Curation State

Homepage-visible palette curation is stored in the same palette-management folder under `palettes/homepage`.

Logical document shape:

```json
{
  "schemaVersion": 1,
  "kind": "palette-homepage-curation",
  "paletteIds": [
    "wled-50-aurora",
    "wled-45-tiamat"
  ]
}
```

Rules:

- The curation document stores only an ordered list of palette ids.
- It does not duplicate palette display names or stop payloads.
- Missing or deleted palette ids are pruned by the manager during load or write.
- Generator-backed startup registrations may appear in the curation list only if the manager chooses to expose them as homepage-eligible entries, but that eligibility remains a manager decision rather than an adapter-side rule.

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
- For `paletteId`, first resolve a registered generator-backed palette and otherwise resolve a persisted stopped-palette record by id.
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

LumaLink should define a stable generator registry independent of C++ type names.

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

## Shipped Palette Definitions

LumaLink does not ship a monolithic `palettes.json` catalog file.

Current runtime behavior:

- The startup catalog ships built-in generator registrations plus optional module startup contributions.
- App data may seed stopped-palette library records through `data/config/palettes/`.
- The current repo seeds WLED-derived gradient stopped palettes into app data using `tools/seed_wled_stopped_palettes.py`, which writes one stopped-palette record per seeded palette.

1. `PaletteCatalogStore::begin()` registers the built-in generator-backed palettes in RAM.
2. Optional modules may contribute additional palette factories during startup.
3. `PaletteCatalogStore::begin()` also loads persisted stopped-palette library records and homepage curation state from the filesystem.
4. Runtime palette creation resolves either inline stop strings or a registered palette id.

Implication:

- The authoritative palette-library behavior now lives in `PaletteCatalogStore` as a manager-owned combination of startup registrations, persisted stopped-palette records, and curation state.
- Each parameterized palette should publish one schema-backed settings contract rather than a descriptor array.
- Palette settings-schema publication should use the same `lumalink::json` authoring path as effects, including explicit `schema_meta` helpers only for approved vendor keys.
- The initial retained vendor-extension vocabulary stays field-local and minimal, with `x-ui-icon` as the only approved first-pass key.
- `default-palettes.json` is obsolete in the current model and should not be treated as a source of truth.

---

## Runtime Ownership Model

LumaLink should separate persisted palette definitions from resolved runtime palette sources.

Suggested conceptual layers:

- `PaletteDefinition`
  - metadata + source descriptor
- `PaletteSourceDefinition`
  - either `stops` or `generatorId + params`
- `PaletteCatalog`
  - startup registrations plus persisted stopped-palette records visible through queries and control surfaces
- `PaletteRegistry`
  - resolves `generatorId`
- `ResolvedPaletteSource`
  - static stop palette or live generator instance
- `PaletteCatalogStore`
  - owns persisted stopped-palette records, homepage curation state, and exposes active catalog entries to rendering, UI, and control APIs

This separation keeps the file format stable even if internal C++ construction paths evolve.

---

## Explicit Non-Goals For Palette Definition Files

The following do not belong in a future palette-definition file as core palette-definition fields:

- wrap mode
- blend mode
- nearest tie-break policy
- per-effect palette blend policy
- transition duration between palettes

Reason:

- These are palette usage and sampling concerns, not palette identity/content concerns.
- They belong in segment/effect/runtime config, not in the palette definition catalog.

---

## Storage Guidance

Current guidance:

1. Do not maintain a shipped monolithic palette-definition catalog beside the runtime registration model.
2. Keep built-in and module-contributed generator registration centralized in startup code.
3. Store manager-owned stopped-palette records under `palettes/` as one MessagePack document per palette.
4. Store homepage curation under `palettes/homepage` as one ordered MessagePack document of palette ids.
5. Treat `PaletteCatalogStore` as the sole owner of palette-library validation, migration, and persisted writes.
6. Treat non-MessagePack palette-library documents as invalid input; `PaletteCatalogStore` reads and writes MessagePack only.

---


