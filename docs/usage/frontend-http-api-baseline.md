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

Current schema-emission note:

- The emitted OpenAPI document now centralizes many request and response schemas under `components.schemas` and references them from operations via `$ref`.
- The generated client now exposes shared named transport types such as `OutputDefinition`, `SegmentDefinition`, `SystemRequest`, `SystemStatus`, `StoppedPaletteRecord`, and `SceneDefinitionDocument` instead of repeating many inline per-operation types.
- The generated `operationCatalog.bodyFields` metadata is no longer a reliable source of request-body field inventories for component-backed request bodies; for those operations it currently emits empty arrays even though the request types themselves are still defined.

## Emitted Operation Baseline

The current emitted client exposes 31 operations across seven areas.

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

Current generated typing note:

- The request is now surfaced through the shared generated type `SystemRequest`.

Current emitted `setSystemState` response shape:

- `outcome: 'updated' | 'accepted' | 'invalid_request' | 'conflict'`
- `stateVersion: number`
- `previousStateVersion?: number | null`

Current generated typing note:

- The response is now surfaced through the shared generated type `SystemControlMutationResult`.

Important emitted system constraint:

- The emitted API still does not expose a dedicated power-mutation action.
- Although brightness `0` and non-zero brightness could be interpreted as off and on semantics, the current shell does not model power writes that way; it only issues brightness mutations through `setSystemState` and keeps the power toggle disabled or unsupported.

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
- Segment definitions now emit the core persisted keys `ttl`, `id`, `cur`, and `runs[].out/ps/pl` instead of the former HTTP-local names `title`, `segmentKey`, `curated`, and `runs[].outputKey/pixelStart/pixelLength`.
- Output definitions do not emit the older browser-normalized shape `{ outputKey, title, type, length, config }`.
- Output and segment mutations currently return plain string outcomes such as `created`, `updated`, and `deleted`, exposed through the shared generated type `MutationOutcome`.
- Segment overview and definition CRUD are present and typed.
- The emitted API does not preserve the older dedicated segment-activation endpoint such as `setRenderingSegmentEnabled`; segment settings should be modeled around definition CRUD and existing curation semantics instead of reviving that legacy route.
- Segment homepage visibility is already carried by `SegmentDefinition.cur` and travels with normal segment-definition CRUD.
- Rendering request and response bodies are now largely component-backed in OpenAPI and surface as shared generated types such as `OutputDefinition`, `OutputDefinitionList`, `SegmentDefinition`, and `SegmentsOverview`.
- Frontend code must not treat an empty `operationCatalog.bodyFields` array as proof that rendering write operations are body-less; those arrays are currently empty because the request bodies are `$ref`-backed.

### 4. Runtime catalogs

- `getEffectCatalog` -> `GET /api/effects`
- `getPaletteCatalog` -> `GET /api/palettes`

Important emitted catalog constraints:

- The generated client now exposes effect and palette catalog reads through shared generated types `EffectCatalog` and `PaletteCatalog`.
- The emitted API still does not expose scene built-in lookup reads.

### 5. Saved palettes and homepage curation

- `listStoppedPalettes` -> `GET /api/palettes/saved`
- `getStoppedPalette` -> `GET /api/palettes/saved/{paletteId}`
- `upsertStoppedPalette` -> `PUT /api/palettes/saved/{paletteId}`
- `removeStoppedPalette` -> `DELETE /api/palettes/saved/{paletteId}`
- `getHomepagePaletteCuration` -> `GET /api/palettes-homepage`
- `setHomepagePaletteCuration` -> `PUT /api/palettes-homepage`

Important emitted palette constraints:

- Saved palette `stops` are still encoded as a serialized string, not as a typed stop array.
- The emitted API document and generated client now expose both palette catalog reads and saved palette persistence flows.
- Palette request and response payloads are now component-backed in OpenAPI and surface through shared generated types such as `StoppedPaletteRecord`, `StoppedPaletteList`, `StoppedPaletteId`, `HomepagePaletteCuration`, and `HomepagePaletteCurationRequest`.

### 6. Presets

- `listPresetKeys` -> `GET /api/presets`
- `getPresetValue` -> `GET /api/presets/{key}`
- `setPresetValue` -> `PUT /api/presets/{key}`
- `removePresetValue` -> `DELETE /api/presets/{key}`

### 7. Saved scenes and homepage curation

- `listScenes` -> `GET /api/scenes/saved`
- `getSceneDefinition` -> `GET /api/scenes/saved/{sceneId}`
- `upsertSceneDefinition` -> `PUT /api/scenes/saved/{sceneId}`
- `removeSceneDefinition` -> `DELETE /api/scenes/saved/{sceneId}`
- `getHomepageSceneIds` -> `GET /api/scenes/homepage`
- `setHomepageSceneIds` -> `PUT /api/scenes/homepage`

Important emitted scene constraints:

- Scene stages now serialize parameters as an array of `{ parameterId, value }` entries.
- Scene records still support CRUD and homepage curation.
- The emitted OpenAPI document and generated client now expose effect catalog and palette catalog reads, but still do not expose built-in lookup reads.
- Scene request and response payloads are now component-backed in OpenAPI and surface through shared generated types such as `SceneLibrary`, `SceneDefinitionDocument`, `SceneId`, `HomepageSceneCuration`, and `HomepageSceneCurationRequest`.

## Missing Legacy Browser Contracts

The current emitted surface still does not expose several legacy route names or contract shapes that the browser previously assumed.

### Replaced shell contracts

- `getSystemRuntimeStatus`
- `getSystemGlobalLight`
- `setSystemGlobalLightPower`
- `setSystemGlobalBrightness`

These legacy shell endpoints are gone as separate operations, but their underlying data and control semantics were folded into `getSystemStatus` and `setSystemState`.

### Removed legacy settings-page mutation endpoints

- `setRenderingSegmentEnabled`

This older dedicated activation route is no longer the target contract for the Segments settings page and should be treated as a stale frontend assumption rather than a backend gap to restore.

### Missing settings-page browser-normalized DTO shapes

- normalized output records using `{ outputKey, title, type, length, config }`
- list envelopes shaped like `{ schemaVersion, stateVersion, outputs }`
- output mutation request wrappers shaped like `{ output: ... }`
- segment mutation request wrappers shaped like `{ segment: ... }`

### Still-missing tool-support contracts

- `listSceneBuiltInLookups`

## Frontend Dependency Classification

This section classifies current browser areas as `supported`, `needs remap`, or `partially supported` against the emitted client.

Cross-cutting generated-client constraint:

- Request-body field introspection via `operationCatalog.bodyFields` is currently incomplete for component-backed request schemas, so page code should derive request typing from the generated shared types instead of those arrays.

### Shell shared chrome

Status: `supported`

Current emitted support:

- `getSystemStatus`
- `setSystemState`

Constraint:

- shell brightness writes are supported through `setSystemState`
- shell power is currently read-only in the shared chrome because there is no dedicated emitted power action and the shell does not collapse power writes into brightness writes

Implication:

- The shell can stay active on the emitted API and no longer needs a route-hiding policy.
- Any future writable shell power control needs either a dedicated emitted power action or an explicit product decision to map power toggles onto brightness writes.

### Palettes tool

Status: `needs remap`

Current browser dependency:

- `modules/palette_management/web/composables/usePalettes.ts` still expects `getPaletteCatalog()` in addition to saved palette and homepage-correction operations.

Current emitted support:

- palette catalog read
- saved palette CRUD
- homepage curation

Gap:

- current palette composables still need remap onto the emitted generated-client palette catalog plus saved-palette surfaces

Implication:

- Saved-palette editing remains supportable now.
- Built-in or animated palette browsing must be removed, hidden, or replaced with explanatory copy until a catalog read exists.

### Scenes tool

Status: `needs remap`

Current browser dependency:

- `modules/scene_management/web/composables/useScenes.ts` still expects `getEffectCatalog()`, `getPaletteCatalog()`, and `listSceneBuiltInLookups()` in addition to Scene CRUD and homepage curation.

Current emitted support:

- effect catalog read
- palette catalog read
- saved Scene CRUD
- homepage curation

Gap:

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

Current generated typing note:

- Shared generated rendering types now exist, but the write-operation `bodyFields` arrays are currently empty for ref-backed request bodies.

Gap:

- output DTOs are compact raw transport objects rather than the older browser-normalized output model
- mutation responses are plain strings, not richer browser envelopes
- current composables still expect normalized list and request-wrapper shapes

Implication:

- Output management is supportable now, but it needs a frontend normalization seam before the page can consume the regenerated client directly.

### Segments settings page

Status: `needs remap`

Current browser dependency:

- `modules/web_frontend/web/composables/useSegments.ts` depends on segments overview, segment-definition CRUD, output list, and a stale separate activation mutation that is no longer part of the intended contract.

Current emitted support:

- segment overview list
- segment-definition get, create or update, and delete
- output list for run selection
- homepage visibility through `segment.curated`

Current generated typing note:

- The shared generated `SegmentDefinition` and `SegmentsOverview` types are usable, but request-body field introspection cannot currently rely on `operationCatalog.bodyFields`.

Gap:

- current composables still expect wrapper DTOs, normalized output records, the deleted dedicated activation workflow, and the former segment field names instead of the emitted core keys

Implication:

- Segment definition CRUD, overview reads, and show-on-home curation are supportable now.
- The remaining work is frontend remap: drop the stale activation call path and consume the emitted segment contracts directly.

### Shell-owned overview and navigation surfaces

Status: `needs remap`

Current browser dependency:

- current navigation and overview pages still reflect the older assumption that Outputs and Segments were absent rather than supportable through remap work.

Implication:

- Navigation policy should promote Outputs again once the page is remapped.
- Segments can remain visible, with homepage curation supported through `segment.cur` once the page stops depending on the deleted activation route.

## Updated Short-Term Policy Decisions

### Decision 1. Shell support continues on the emitted system contract

- Keep the shell active.
- Continue to use `getSystemStatus` and `setSystemState`.
- Model shell power through `setSystemState` brightness semantics, with `0` meaning off and non-zero brightness meaning on.

### Decision 2. Outputs return to active frontend scope

- Keep Outputs in the frontend backlog and visible navigation plan.
- Normalize compact output DTOs at the browser boundary instead of treating Outputs as unsupported.

### Decision 3. Segments remain visible with limited scope

- Keep segment overview and definition CRUD in scope.
- Keep show-on-home behavior on the existing `segment.cur` field.
- Remove the stale dedicated activation call path from the frontend instead of treating it as a backend contract gap.

### Decision 4. Palettes and Scenes remain browser-visible

- Keep Palettes and Scenes visible as browser tools.
- Use the emitted generated-client catalog reads where they now exist.
- Do not imply scene built-in lookup or metadata-driven editing support beyond what the emitted OpenAPI surface currently documents.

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