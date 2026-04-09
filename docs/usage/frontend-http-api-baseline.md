# Frontend HTTP API Baseline

## Purpose

This note captures the browser-facing HTTP API baseline after the backend HTTP surface was simplified and regenerated.

Use this file as the browser source of truth for:

- which emitted REST operations currently exist,
- which legacy browser assumptions no longer match the emitted client, and
- which shell and page areas are currently supportable, need remapping, or remain partially unsupported.

This note is intentionally frontend-focused. It does not redefine backend ownership or transport architecture.

Primary source inputs:

- `web/build-generated/http-openapi.json`
- `web/src/api/generated-client.ts`

## Emitted Operation Baseline

The current emitted client exposes 29 operations across six areas.

### 1. OpenAPI document

- `getOpenApiDocument` -> `GET /api/openapi.json`

### 2. System

- `getSystemStatus` -> `GET /api/system/`
- `setSystemState` -> `POST /api/system/`
- `getHardwareSnapshot` -> `GET /api/system/hardware`

Current emitted `getSystemStatus` shape:

- `power: boolean`
- `brightness: number`
- `maxBrightness: number`
- `lifecycleState: string`
- `ready: boolean`
- `degraded: boolean`
- `millisecondsPerTick: number`
- `degradedReasons: string[]`

Current emitted `setSystemState` request shape:

- `action: 'brightness' | 'shutdown' | 'reboot'`
- `brightness?: number | null`

Current emitted `setSystemState` response shape:

- `outcome: 'updated' | 'accepted' | 'invalid_request' | 'conflict'`
- `stateVersion: number`
- `previousStateVersion?: number | null`

Important emitted system constraint:

- The emitted API still does not expose a dedicated power-mutation action, so shell power remains read-only even though system status reports a power flag.

### 3. Rendering topology and output management

- `getRenderingOutputCapabilities` -> `GET /api/rendering/output-capabilities`
- `getRenderingOutputs` -> `GET /api/rendering/outputs`
- `addRenderingOutput` -> `POST /api/rendering/outputs`
- `getRenderingOutput` -> `GET /api/rendering/outputs/{outputKey}`
- `removeRenderingOutput` -> `DELETE /api/rendering/outputs/{outputKey}`
- `getRenderingSegmentDefinition` -> `GET /api/rendering/segment-definitions/{segmentKey}`
- `removeRenderingSegmentDefinition` -> `DELETE /api/rendering/segment-definitions/{segmentKey}`
- `addRenderingSegmentDefinition` -> `POST /api/rendering/segment-definitions`
- `getRenderingSegmentsOverview` -> `GET /api/rendering/segments/overview`

Important emitted rendering constraints:

- Output definitions now emit a typed compact firmware DTO using raw persisted keys such as `id`, `ttl`, `en`, `tp`, `drv`, `len`, `pin`, `pins`, `tim`, and `chan`.
- Output definitions do not emit the older browser-normalized shape `{ outputKey, title, type, length, config }`.
- Output and segment mutations currently return plain string outcomes such as `created`, `updated`, and `deleted`.
- Segment overview and definition CRUD are present and typed.
- The emitted API still does not expose a dedicated segment activation mutation such as `setRenderingSegmentEnabled`.
- Segment homepage visibility is already carried by `SegmentDefinition.curated` and travels with normal segment-definition CRUD.

### 4. Saved palettes and homepage curation

- `listStoppedPalettes` -> `GET /api/palettes/saved`
- `getStoppedPalette` -> `GET /api/palettes/saved/{paletteId}`
- `upsertStoppedPalette` -> `PUT /api/palettes/saved/{paletteId}`
- `removeStoppedPalette` -> `DELETE /api/palettes/saved/{paletteId}`
- `getHomepagePaletteCuration` -> `GET /api/palettes-homepage`
- `setHomepagePaletteCuration` -> `PUT /api/palettes-homepage`

Important emitted palette constraints:

- Saved palette `stops` are still encoded as a serialized string, not as a typed stop array.
- The emitted API currently exposes saved palettes only.
- The emitted API does not currently expose a separate built-in or animated palette catalog.

### 5. Presets

- `listPresetKeys` -> `GET /api/presets`
- `getPresetValue` -> `GET /api/presets/{key}`
- `setPresetValue` -> `PUT /api/presets/{key}`
- `removePresetValue` -> `DELETE /api/presets/{key}`

### 6. Saved scenes and homepage curation

- `listScenes` -> `GET /api/scenes/saved`
- `getSceneDefinition` -> `GET /api/scenes/saved/{sceneId}`
- `upsertSceneDefinition` -> `PUT /api/scenes/saved/{sceneId}`
- `removeSceneDefinition` -> `DELETE /api/scenes/saved/{sceneId}`
- `getHomepageSceneIds` -> `GET /api/scenes/homepage`
- `setHomepageSceneIds` -> `PUT /api/scenes/homepage`

Important emitted scene constraints:

- Scene stages now serialize parameters as an array of `{ parameterId, value }` entries.
- Scene records still support CRUD and homepage curation.
- The emitted API does not currently expose effect catalog, palette catalog, or built-in lookup reads.

## Missing Legacy Browser Contracts

The current emitted surface still does not expose several routes or contract shapes that the browser previously assumed.

### Missing shell contracts

- `getSystemRuntimeStatus`
- `getSystemGlobalLight`
- `setSystemGlobalLightPower`
- `setSystemGlobalBrightness`

### Missing settings-page mutation endpoints

- `setRenderingSegmentEnabled`

### Missing settings-page browser-normalized DTO shapes

- normalized output records using `{ outputKey, title, type, length, config }`
- list envelopes shaped like `{ schemaVersion, stateVersion, outputs }`
- output mutation request wrappers shaped like `{ output: ... }`
- segment mutation request wrappers shaped like `{ segment: ... }`

### Missing tool-support contracts

- `getPaletteCatalog`
- `getEffectCatalog`
- `listSceneBuiltInLookups`

## Frontend Dependency Classification

This section classifies current browser areas as `supported`, `needs remap`, or `partially supported` against the emitted client.

### Shell shared chrome

Status: `supported`

Current emitted support:

- `getSystemStatus`
- `setSystemState`

Constraint:

- shell brightness writes are supported, but shell power must remain read-only until the backend exposes a power mutation action

Implication:

- The shell can stay active on the emitted API and no longer needs a route-hiding policy.

### Palettes tool

Status: `needs remap`

Current browser dependency:

- `modules/palette_management/web/composables/usePalettes.ts` still expects `getPaletteCatalog()` in addition to saved palette and homepage-correction operations.

Current emitted support:

- saved palette CRUD
- homepage curation

Gap:

- no emitted built-in or animated palette catalog

Implication:

- Saved-palette editing remains supportable now.
- Built-in or animated palette browsing must be removed, hidden, or replaced with explanatory copy until a catalog read exists.

### Scenes tool

Status: `needs remap`

Current browser dependency:

- `modules/scene_management/web/composables/useScenes.ts` still expects `getEffectCatalog()`, `getPaletteCatalog()`, and `listSceneBuiltInLookups()` in addition to Scene CRUD and homepage curation.

Current emitted support:

- saved Scene CRUD
- homepage curation

Gap:

- no emitted effect catalog
- no emitted palette catalog
- no emitted built-in lookup list

Implication:

- Scene record management remains supportable now.
- Rich editor affordances that depend on effect metadata, palette metadata, or lookup inventories must be narrowed or temporarily removed.

### Outputs settings page

Status: `needs remap`

Current browser dependency:

- `modules/web_frontend/web/composables/useOutputs.ts` depends on output CRUD, output capability reads, and hardware snapshot, but it still assumes normalized browser DTOs instead of the emitted compact transport shape.

Current emitted support:

- output list, item read, create or update, and delete
- output capability schema reads
- hardware snapshot

Gap:

- output DTOs are compact raw transport objects rather than the older browser-normalized output model
- mutation responses are plain strings, not richer browser envelopes
- current composables still expect normalized list and request-wrapper shapes

Implication:

- Output management is supportable now, but it needs a frontend normalization seam before the page can consume the regenerated client directly.

### Segments settings page

Status: `partially supported`

Current browser dependency:

- `modules/web_frontend/web/composables/useSegments.ts` depends on segments overview, segment-definition CRUD, output list, and a separate activation mutation that is not emitted.

Current emitted support:

- segment overview list
- segment-definition get, create or update, and delete
- output list for run selection
- homepage visibility through `segment.curated`

Gap:

- no emitted dedicated segment activation mutation endpoint
- current composables still expect wrapper DTOs and normalized output records

Implication:

- Segment definition CRUD, overview reads, and show-on-home curation are supportable now.
- Only the separate active or enabled toggle must remain disabled, removed, or reworked until the backend exposes a supported mutation contract.

### Shell-owned overview and navigation surfaces

Status: `needs remap`

Current browser dependency:

- current navigation and overview pages still reflect the older assumption that Outputs and Segments were absent rather than supportable through remap work.

Implication:

- Navigation policy should promote Outputs again once the page is remapped.
- Segments can remain visible, with homepage curation supported through `segment.curated` and any unsupported activation workflow made explicit.

## Updated Short-Term Policy Decisions

### Decision 1. Shell support continues on the emitted system contract

- Keep the shell active.
- Continue to use `getSystemStatus` and `setSystemState`.
- Keep power-toggle UI disabled until a power mutation route exists.

### Decision 2. Outputs return to active frontend scope

- Keep Outputs in the frontend backlog and visible navigation plan.
- Normalize compact output DTOs at the browser boundary instead of treating Outputs as unsupported.

### Decision 3. Segments remain visible with limited scope

- Keep segment overview and definition CRUD in scope.
- Keep show-on-home behavior on the existing `segment.curated` field.
- Do not imply support for a separate runtime activation toggle until a dedicated mutation route exists.

### Decision 4. Palettes and Scenes remain browser-visible

- Keep Palettes and Scenes visible as browser tools.
- Narrow both pages to the emitted saved-record contracts they actually have.
- Do not imply built-in catalogs or metadata-driven editing support that the emitted API does not currently provide.

### Decision 5. Hardware stays scoped

- Treat `getHardwareSnapshot` as a diagnostics or settings-adjacent read, not as part of default shell hydration.
- Revisit this only if a shell UX need appears that cannot be served from `getSystemStatus`.

### Decision 6. Presets stay out of navigation for now

- Do not add a Presets page during this phase.
- Revisit presets as a separate tool decision after shell, rendering pages, scenes, and palettes are stable on the emitted API.

## Implementation Guidance

- Prefer explicit frontend-owned normalization seams over reviving deleted generated-client method names.
- Treat compact rendering output DTOs as a transport contract, not as a page-ready browser model.
- Treat segment homepage visibility as definition-owned curation metadata, not as a missing runtime capability.
- Keep the emitted OpenAPI and generated client as the contract source of truth until a newer backend surface lands.
- When browser behavior depends on data not present in the emitted API, narrow the UX instead of inventing substitute contracts.

## Related References

- `docs/backlog/task-lists/003-api-reorganization-backlog.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/web-ux-backend-contracts.md`