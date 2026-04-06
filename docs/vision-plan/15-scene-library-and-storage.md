# Scene Library And Storage

This document defines the control-side ownership and persisted storage model for Scene definitions after the first Scene-library backend work in Phase F.

## Design Summary

- PicoLED keeps Scene-definition storage separate from the generic preset key or value store.
- `SceneManager` is the control-side owner for Scene-definition library records and homepage Scene curation state.
- `SceneManager` performs Scene-library filesystem I/O directly against its managed document roots rather than routing Scene documents through `PresetValueStore`.
- Scene-definition records are persisted as one JSON document per Scene under a dedicated Scene library root.
- `SceneManager` keeps lightweight Scene ids and homepage curation in memory and loads full Scene-definition records from the filesystem on demand.
- Homepage Scene curation is persisted separately as an ordered list of Scene ids.
- Applying a Scene remains a control-side translation flow that resolves stored Scene specs into ordinary `effectStages[]` mutations through `RenderingManager`.
- Scene application remains palette-independent: stored Scene specs do not own palette selection or palette settings.

## Persisted Scene Documents

Persisted Scene-definition records should live under `scenes/library/<scene-id>` as one JSON document per Scene.

Recommended document shape:

```json
{
  "schemaVersion": 1,
  "kind": "scene-definition",
  "id": "temporal-rainbow-breath",
  "displayName": "Temporal Rainbow Breath Cycle",
  "description": "Full-spectrum hue rotation modulated by a smooth breathing intensity envelope.",
  "tags": ["ambient", "slow"],
  "version": 1,
  "abstractParameters": [
    {
      "id": "speed",
      "displayName": "Speed",
      "type": "Slider",
      "minValue": 1,
      "maxValue": 10,
      "defaultValue": 5
    }
  ],
  "stages": [
    {
      "stageIndex": 0,
      "effectId": "colorloop",
      "parameters": {
        "scale_palette": false,
        "phase_rate": {
          "expr": "speed * -3800 + 42000"
        }
      }
    }
  ]
}
```

Field rules:

- `schemaVersion`: required integer document version used by `SceneManager` for migration and validation.
- `kind`: required discriminator; current value is `scene-definition`.
- `id`: required stable Scene identifier and persisted file name.
- `displayName`: required human-facing title.
- `description`: optional human-facing summary.
- `tags`: optional ordered tag list.
- `version`: required Scene-spec version from the authored document.
- `abstractParameters`: required ordered array matching the Scene-definition specification.
- `stages`: required ordered array matching the Scene-definition specification.

Ownership rules:

- `SceneManager` owns loading, validation, normalization, migration, caching, insert, update, and delete behavior for Scene-definition records.
- Adapters may submit authored Scene-definition payloads, but they do not own the persisted document contract.
- Browser durable cache state remains a projection layer only and must not become the persisted truth.

## Homepage Scene Curation

Homepage-visible Scene curation should live under `scenes/curation/homepage` as one ordered JSON document.

Recommended document shape:

```json
{
  "schemaVersion": 1,
  "kind": "scene-homepage-curation",
  "sceneIds": [
    "temporal-rainbow-breath",
    "aurora-slow-rise"
  ]
}
```

Rules:

- The curation document stores only ordered Scene ids.
- It does not duplicate Scene titles, descriptions, tags, or stage payloads.
- Missing or deleted Scene ids are pruned by the manager during load or write.
- Homepage eligibility is a manager-owned rule; adapters project the curated ids rather than inferring homepage visibility from unrelated metadata.

## Validation And Versioning Rules

`SceneManager` owns these validation and versioning responsibilities:

- validate top-level document identity fields such as `id`, `displayName`, `kind`, and `schemaVersion`,
- validate Scene-definition structural requirements from [A4-scene-definition.md](../backlog/plan/architecture/A4-scene-definition.md),
- preserve authored `version` as Scene-spec version metadata,
- maintain a manager-owned library state version for CRUD and curation changes,
- prune duplicate or missing ids from homepage curation,
- reject writes that would shadow or collide with invalid Scene ids.

This separates authored Scene-spec versioning from manager-owned cache and curation versioning.

## Control Boundary

`SceneManager` is the library owner, not the render-state owner.

- `SceneManager` owns stored Scene-definition documents and homepage Scene curation state.
- `RenderingManager` remains the authoritative owner for committed render-state mutations, including `effectStages[]` updates.
- `SceneApplicationService` now reads one Scene-definition record from `SceneManager`, resolves it against abstract parameter input, and applies the result through the existing rendering mutation seam rather than bypassing it.

## Browser Implication

Browser Scene-management pages should treat `SceneManager` as the persisted truth for saved Scene records and homepage Scene curation.

- Browser durable cache may store last-known Scene records for warm startup.
- Browser drafts remain local unsaved working state.
- Browser apply flows should continue to translate Scene specs into ordinary rendering mutations instead of assuming render-side Scene execution.