// AUTO-GENERATED API CLIENT. DO NOT EDIT.
// Generated from web/build-generated/http-openapi.json.

export type OperationParameterSourceKind = 'path' | 'query';

export interface OperationParameterDescriptor
{
  sourceKind: OperationParameterSourceKind;
  sourceName: string;
  payloadField: string;
}

export interface OperationDescriptor
{
  operationId: string;
  proxyPath: string;
  bindingKind: string;
  addressTemplate: string;
  parameters: OperationParameterDescriptor[];
  bodyFields: string[];
}

export interface GeneratedApiClientOptions
{
  fetchImpl?: typeof fetch;
}

export const operationCatalog = {
  "getOpenApiDocument": {
    "operationId": "getOpenApiDocument",
    "proxyPath": "getOpenApiDocument",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/openapi.json",
    "parameters": [],
    "bodyFields": []
  },
  "getRenderingOutputCapabilities": {
    "operationId": "getRenderingOutputCapabilities",
    "proxyPath": "getRenderingOutputCapabilities",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/output-capabilities",
    "parameters": [],
    "bodyFields": []
  },
  "getRenderingOutputs": {
    "operationId": "getRenderingOutputs",
    "proxyPath": "getRenderingOutputs",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/outputs",
    "parameters": [],
    "bodyFields": []
  },
  "addRenderingOutput": {
    "operationId": "addRenderingOutput",
    "proxyPath": "addRenderingOutput",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/outputs",
    "parameters": [],
    "bodyFields": []
  },
  "getRenderingOutput": {
    "operationId": "getRenderingOutput",
    "proxyPath": "getRenderingOutput",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/outputs/{outputKey}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "outputKey",
        "payloadField": "outputKey"
      }
    ],
    "bodyFields": []
  },
  "removeRenderingOutput": {
    "operationId": "removeRenderingOutput",
    "proxyPath": "removeRenderingOutput",
    "bindingKind": "rest.DELETE",
    "addressTemplate": "/api/rendering/outputs/{outputKey}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "outputKey",
        "payloadField": "outputKey"
      }
    ],
    "bodyFields": []
  },
  "getRenderingSegmentDefinition": {
    "operationId": "getRenderingSegmentDefinition",
    "proxyPath": "getRenderingSegmentDefinition",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segment-definitions/{segmentKey}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
    "bodyFields": []
  },
  "removeRenderingSegmentDefinition": {
    "operationId": "removeRenderingSegmentDefinition",
    "proxyPath": "removeRenderingSegmentDefinition",
    "bindingKind": "rest.DELETE",
    "addressTemplate": "/api/rendering/segment-definitions/{segmentKey}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
    "bodyFields": []
  },
  "addRenderingSegmentDefinition": {
    "operationId": "addRenderingSegmentDefinition",
    "proxyPath": "addRenderingSegmentDefinition",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/segment-definitions",
    "parameters": [],
    "bodyFields": []
  },
  "getRenderingSegmentsOverview": {
    "operationId": "getRenderingSegmentsOverview",
    "proxyPath": "getRenderingSegmentsOverview",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segments/overview",
    "parameters": [],
    "bodyFields": []
  },
  "getSystemStatus": {
    "operationId": "getSystemStatus",
    "proxyPath": "getSystemStatus",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/",
    "parameters": [],
    "bodyFields": []
  },
  "setSystemState": {
    "operationId": "setSystemState",
    "proxyPath": "setSystemState",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/system/",
    "parameters": [],
    "bodyFields": []
  },
  "getHardwareSnapshot": {
    "operationId": "getHardwareSnapshot",
    "proxyPath": "getHardwareSnapshot",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/hardware",
    "parameters": [],
    "bodyFields": []
  },
  "getEffectCatalog": {
    "operationId": "getEffectCatalog",
    "proxyPath": "getEffectCatalog",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/effects",
    "parameters": [],
    "bodyFields": []
  },
  "getPaletteCatalog": {
    "operationId": "getPaletteCatalog",
    "proxyPath": "getPaletteCatalog",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes",
    "parameters": [],
    "bodyFields": []
  },
  "listStoppedPalettes": {
    "operationId": "listStoppedPalettes",
    "proxyPath": "listStoppedPalettes",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes/saved",
    "parameters": [],
    "bodyFields": []
  },
  "getStoppedPalette": {
    "operationId": "getStoppedPalette",
    "proxyPath": "getStoppedPalette",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes/saved/{paletteId}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "paletteId",
        "payloadField": "paletteId"
      }
    ],
    "bodyFields": []
  },
  "upsertStoppedPalette": {
    "operationId": "upsertStoppedPalette",
    "proxyPath": "upsertStoppedPalette",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/palettes/saved/{paletteId}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "paletteId",
        "payloadField": "paletteId"
      }
    ],
    "bodyFields": []
  },
  "removeStoppedPalette": {
    "operationId": "removeStoppedPalette",
    "proxyPath": "removeStoppedPalette",
    "bindingKind": "rest.DELETE",
    "addressTemplate": "/api/palettes/saved/{paletteId}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "paletteId",
        "payloadField": "paletteId"
      }
    ],
    "bodyFields": []
  },
  "getHomepagePaletteCuration": {
    "operationId": "getHomepagePaletteCuration",
    "proxyPath": "getHomepagePaletteCuration",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes-homepage",
    "parameters": [],
    "bodyFields": []
  },
  "setHomepagePaletteCuration": {
    "operationId": "setHomepagePaletteCuration",
    "proxyPath": "setHomepagePaletteCuration",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/palettes-homepage",
    "parameters": [],
    "bodyFields": []
  },
  "listPresetKeys": {
    "operationId": "listPresetKeys",
    "proxyPath": "listPresetKeys",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/presets",
    "parameters": [
      {
        "sourceKind": "query",
        "sourceName": "prefix",
        "payloadField": "prefix"
      }
    ],
    "bodyFields": []
  },
  "getPresetValue": {
    "operationId": "getPresetValue",
    "proxyPath": "getPresetValue",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/presets/{key}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "key",
        "payloadField": "key"
      }
    ],
    "bodyFields": []
  },
  "setPresetValue": {
    "operationId": "setPresetValue",
    "proxyPath": "setPresetValue",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/presets/{key}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "key",
        "payloadField": "key"
      }
    ],
    "bodyFields": []
  },
  "removePresetValue": {
    "operationId": "removePresetValue",
    "proxyPath": "removePresetValue",
    "bindingKind": "rest.DELETE",
    "addressTemplate": "/api/presets/{key}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "key",
        "payloadField": "key"
      }
    ],
    "bodyFields": []
  },
  "listScenes": {
    "operationId": "listScenes",
    "proxyPath": "listScenes",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/scenes/saved",
    "parameters": [],
    "bodyFields": []
  },
  "getSceneDefinition": {
    "operationId": "getSceneDefinition",
    "proxyPath": "getSceneDefinition",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/scenes/saved/{sceneId}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "sceneId",
        "payloadField": "sceneId"
      }
    ],
    "bodyFields": []
  },
  "upsertSceneDefinition": {
    "operationId": "upsertSceneDefinition",
    "proxyPath": "upsertSceneDefinition",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/scenes/saved/{sceneId}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "sceneId",
        "payloadField": "sceneId"
      }
    ],
    "bodyFields": []
  },
  "removeSceneDefinition": {
    "operationId": "removeSceneDefinition",
    "proxyPath": "removeSceneDefinition",
    "bindingKind": "rest.DELETE",
    "addressTemplate": "/api/scenes/saved/{sceneId}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "sceneId",
        "payloadField": "sceneId"
      }
    ],
    "bodyFields": []
  },
  "getHomepageSceneIds": {
    "operationId": "getHomepageSceneIds",
    "proxyPath": "getHomepageSceneIds",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/scenes/homepage",
    "parameters": [],
    "bodyFields": []
  },
  "setHomepageSceneIds": {
    "operationId": "setHomepageSceneIds",
    "proxyPath": "setHomepageSceneIds",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/scenes/homepage",
    "parameters": [],
    "bodyFields": []
  }
} as const satisfies Record<string, OperationDescriptor>;

export interface OutputCapabilitiesItem {
  type: string;
  description: string;
  configSchema: unknown;
  resourceHints: Array<string>;
}

export type OutputCapabilities = Array<OutputCapabilitiesItem>;

export interface OutputDefinitionListItemTimOption1 {
  tah: number;
  tal: number;
  tbh: number;
  tbl: number;
  rst: number;
  cad: number;
}

export interface OutputDefinitionListItemChanOption1 {
  r?: (number|null);
  g?: (number|null);
  b?: (number|null);
  w?: (number|null);
  c?: (number|null);
}

export interface OutputDefinitionListItem {
  id: string;
  ttl?: (string|null);
  en?: (boolean|null);
  tp?: (string|null);
  drv?: (string|null);
  len?: (number|null);
  rev?: (boolean|null);
  inv?: (boolean|null);
  igm?: (boolean|null);
  gam?: (string|null);
  awl?: (boolean|null);
  ord?: (string|null);
  pcm?: (string|null);
  tim?: (OutputDefinitionListItemTimOption1|null);
  idh?: (boolean|null);
  pin?: (number|null);
  pins?: (Array<number>|null);
  pio?: (number|null);
  freq?: (number|null);
  prov?: (string|null);
  chan?: (OutputDefinitionListItemChanOption1|null);
  px?: (boolean|null);
}

export type OutputDefinitionList = Array<OutputDefinitionListItem>;

export interface OutputDefinitionTimOption1 {
  tah: number;
  tal: number;
  tbh: number;
  tbl: number;
  rst: number;
  cad: number;
}

export interface OutputDefinitionChanOption1 {
  r?: (number|null);
  g?: (number|null);
  b?: (number|null);
  w?: (number|null);
  c?: (number|null);
}

export interface OutputDefinition {
  id: string;
  ttl?: (string|null);
  en?: (boolean|null);
  tp?: (string|null);
  drv?: (string|null);
  len?: (number|null);
  rev?: (boolean|null);
  inv?: (boolean|null);
  igm?: (boolean|null);
  gam?: (string|null);
  awl?: (boolean|null);
  ord?: (string|null);
  pcm?: (string|null);
  tim?: (OutputDefinitionTimOption1|null);
  idh?: (boolean|null);
  pin?: (number|null);
  pins?: (Array<number>|null);
  pio?: (number|null);
  freq?: (number|null);
  prov?: (string|null);
  chan?: (OutputDefinitionChanOption1|null);
  px?: (boolean|null);
}

export type MutationOutcome = string;

export interface SegmentDefinitionRunsItem {
  out: string;
  ps: number;
  pl: number;
}

export interface SegmentDefinition {
  ttl: string;
  id: string;
  cur: boolean;
  runs: Array<SegmentDefinitionRunsItem>;
}

export interface SegmentsOverviewItemSegmentRunsItem {
  out: string;
  ps: number;
  pl: number;
}

export interface SegmentsOverviewItemSegment {
  ttl: string;
  id: string;
  cur: boolean;
  runs: Array<SegmentsOverviewItemSegmentRunsItem>;
}

export interface SegmentsOverviewItem {
  segment: SegmentsOverviewItemSegment;
  active: boolean;
}

export type SegmentsOverview = Array<SegmentsOverviewItem>;

export interface SystemStatus {
  power: boolean;
  brightness: number;
  maxBrightness: number;
  lifecycleState: string;
  ready: boolean;
  degraded: boolean;
  millisecondsPerTick: number;
  degradedReasons: Array<string>;
}

export interface SystemControlMutationResult {
  outcome: ('updated'|'accepted'|'invalid_request'|'conflict');
  stateVersion: number;
  previousStateVersion?: (number|null);
}

export interface HardwareSnapshotResourcePoolsItem {
  resourceType: string;
  totalCount: number;
  allocatedCount: number;
  availableCount: number;
  individuallyAddressable: boolean;
}

export interface HardwareSnapshotAllocationsItem {
  resourceType: string;
  index: number;
  owner: string;
  ownerKey: string;
  purpose: string;
}

export interface HardwareSnapshot {
  resourcePools: Array<HardwareSnapshotResourcePoolsItem>;
  allocations: Array<HardwareSnapshotAllocationsItem>;
}

export interface SystemRequest {
  action: ('brightness'|'shutdown'|'reboot');
  brightness?: (number|null);
}

export interface EffectCatalogItemParametersItemOptionsItem {
  id: string;
  displayName: string;
}

export interface EffectCatalogItemParametersItem {
  id: string;
  displayName: string;
  icon: string;
  valueType: ('integer'|'float'|'boolean'|'enum'|'color');
  controlType: ('auto'|'slider'|'numeric'|'color-picker'|'radio'|'select');
  initialValue: (number|boolean|string);
  minValue: number;
  maxValue: number;
  options: Array<EffectCatalogItemParametersItemOptionsItem>;
  unit?: (string|null);
}

export interface EffectCatalogItem {
  id: string;
  displayName: string;
  sourceModule: string;
  description: string;
  tags: string;
  parameters: Array<EffectCatalogItemParametersItem>;
}

export type EffectCatalog = Array<EffectCatalogItem>;

export interface PaletteCatalogItemParametersItemOptionsItem {
  id: string;
  displayName: string;
}

export interface PaletteCatalogItemParametersItem {
  id: string;
  displayName: string;
  icon: string;
  valueType: ('integer'|'float'|'boolean'|'enum'|'color');
  controlType: ('auto'|'slider'|'numeric'|'color-picker'|'radio'|'select');
  initialValue: (number|boolean|string);
  minValue: number;
  maxValue: number;
  options: Array<PaletteCatalogItemParametersItemOptionsItem>;
  unit?: (string|null);
}

export interface PaletteCatalogItem {
  id: string;
  displayName: string;
  parameters: Array<PaletteCatalogItemParametersItem>;
}

export type PaletteCatalog = Array<PaletteCatalogItem>;

export interface StoppedPaletteListItem {
  id: string;
  displayName: string;
  stops: string;
}

export type StoppedPaletteList = Array<StoppedPaletteListItem>;

export interface StoppedPaletteRecord {
  id: string;
  displayName: string;
  stops: string;
}

export type StoppedPaletteId = string;

export type HomepagePaletteCuration = Array<string>;

export interface HomepagePaletteCurationRequest {
  paletteIds: Array<string>;
}

export interface SceneLibraryItemAbstractParametersItemChoicesItem {
  displayName: string;
  value: (number|string);
}

export interface SceneLibraryItemAbstractParametersItem {
  id: string;
  displayName: string;
  type: ('Slider'|'Toggle'|'Select'|'Lookup');
  minValue?: (number|null);
  maxValue?: (number|null);
  defaultValue?: (number|null);
  choices: Array<SceneLibraryItemAbstractParametersItemChoicesItem>;
  defaultChoice?: (number|null);
  builtInType?: (string|null);
  unit?: (string|null);
  icon?: (string|null);
}

export interface SceneLibraryItemStagesItemParametersItemValueOption2 {
  expr: string;
}

export interface SceneLibraryItemStagesItemParametersItemValueOption3 {
  ref: string;
}

export interface SceneLibraryItemStagesItemParametersItem {
  parameterId: string;
  value: ((number|boolean|string)|SceneLibraryItemStagesItemParametersItemValueOption2|SceneLibraryItemStagesItemParametersItemValueOption3);
}

export interface SceneLibraryItemStagesItem {
  stageIndex: number;
  effectId: string;
  parameters: Array<SceneLibraryItemStagesItemParametersItem>;
}

export interface SceneLibraryItem {
  schemaVersion: number;
  kind: string;
  id: string;
  displayName: string;
  description: string;
  tags: Array<string>;
  version: number;
  abstractParameters: Array<SceneLibraryItemAbstractParametersItem>;
  stages: Array<SceneLibraryItemStagesItem>;
}

export type SceneLibrary = Array<SceneLibraryItem>;

export interface SceneDefinitionDocumentAbstractParametersItemChoicesItem {
  displayName: string;
  value: (number|string);
}

export interface SceneDefinitionDocumentAbstractParametersItem {
  id: string;
  displayName: string;
  type: ('Slider'|'Toggle'|'Select'|'Lookup');
  minValue?: (number|null);
  maxValue?: (number|null);
  defaultValue?: (number|null);
  choices: Array<SceneDefinitionDocumentAbstractParametersItemChoicesItem>;
  defaultChoice?: (number|null);
  builtInType?: (string|null);
  unit?: (string|null);
  icon?: (string|null);
}

export interface SceneDefinitionDocumentStagesItemParametersItemValueOption2 {
  expr: string;
}

export interface SceneDefinitionDocumentStagesItemParametersItemValueOption3 {
  ref: string;
}

export interface SceneDefinitionDocumentStagesItemParametersItem {
  parameterId: string;
  value: ((number|boolean|string)|SceneDefinitionDocumentStagesItemParametersItemValueOption2|SceneDefinitionDocumentStagesItemParametersItemValueOption3);
}

export interface SceneDefinitionDocumentStagesItem {
  stageIndex: number;
  effectId: string;
  parameters: Array<SceneDefinitionDocumentStagesItemParametersItem>;
}

export interface SceneDefinitionDocument {
  schemaVersion: number;
  kind: string;
  id: string;
  displayName: string;
  description: string;
  tags: Array<string>;
  version: number;
  abstractParameters: Array<SceneDefinitionDocumentAbstractParametersItem>;
  stages: Array<SceneDefinitionDocumentStagesItem>;
}

export type SceneId = string;

export type HomepageSceneCuration = Array<string>;

export interface HomepageSceneCurationRequest {
  sceneIds: Array<string>;
}

export type GetOpenApiDocumentRequest = undefined;

export type GetOpenApiDocumentResponse = null;

export type GetRenderingOutputCapabilitiesRequest = undefined;

export type GetRenderingOutputCapabilitiesResponse = OutputCapabilities;

export type GetRenderingOutputsRequest = undefined;

export type GetRenderingOutputsResponse = OutputDefinitionList;

export type AddRenderingOutputRequest = OutputDefinition;

export type AddRenderingOutputResponse = MutationOutcome;

export interface GetRenderingOutputRequest {
  outputKey: string;
}

export type GetRenderingOutputResponse = OutputDefinition;

export interface RemoveRenderingOutputRequest {
  outputKey: string;
}

export type RemoveRenderingOutputResponse = MutationOutcome;

export interface GetRenderingSegmentDefinitionRequest {
  segmentKey: string;
}

export type GetRenderingSegmentDefinitionResponse = SegmentDefinition;

export interface RemoveRenderingSegmentDefinitionRequest {
  segmentKey: string;
}

export type RemoveRenderingSegmentDefinitionResponse = MutationOutcome;

export type AddRenderingSegmentDefinitionRequest = SegmentDefinition;

export type AddRenderingSegmentDefinitionResponse = MutationOutcome;

export type GetRenderingSegmentsOverviewRequest = undefined;

export type GetRenderingSegmentsOverviewResponse = SegmentsOverview;

export type GetSystemStatusRequest = undefined;

export type GetSystemStatusResponse = SystemStatus;

export type SetSystemStateRequest = SystemRequest;

export type SetSystemStateResponse = SystemControlMutationResult;

export type GetHardwareSnapshotRequest = undefined;

export type GetHardwareSnapshotResponse = HardwareSnapshot;

export type GetEffectCatalogRequest = undefined;

export type GetEffectCatalogResponse = EffectCatalog;

export type GetPaletteCatalogRequest = undefined;

export type GetPaletteCatalogResponse = PaletteCatalog;

export type ListStoppedPalettesRequest = undefined;

export type ListStoppedPalettesResponse = StoppedPaletteList;

export interface GetStoppedPaletteRequest {
  paletteId: string;
}

export type GetStoppedPaletteResponse = StoppedPaletteRecord;

export interface UpsertStoppedPaletteRequest {
  paletteId: string;
  body: StoppedPaletteRecord;
}

export type UpsertStoppedPaletteResponse = StoppedPaletteId;

export interface RemoveStoppedPaletteRequest {
  paletteId: string;
}

export type RemoveStoppedPaletteResponse = StoppedPaletteId;

export type GetHomepagePaletteCurationRequest = undefined;

export type GetHomepagePaletteCurationResponse = HomepagePaletteCuration;

export type SetHomepagePaletteCurationRequest = HomepagePaletteCurationRequest;

export type SetHomepagePaletteCurationResponse = HomepagePaletteCuration;

export interface ListPresetKeysRequest {
  prefix?: string;
}

export type ListPresetKeysResponse = Array<string>;

export interface GetPresetValueRequest {
  key: string;
}

export type GetPresetValueResponse = object;

export interface SetPresetValueRequest {
  key: string;
  body: object;
}

export type SetPresetValueResponse = string;

export interface RemovePresetValueRequest {
  key: string;
}

export type RemovePresetValueResponse = string;

export type ListScenesRequest = undefined;

export type ListScenesResponse = SceneLibrary;

export interface GetSceneDefinitionRequest {
  sceneId: string;
}

export type GetSceneDefinitionResponse = SceneDefinitionDocument;

export interface UpsertSceneDefinitionRequest {
  sceneId: string;
  body: SceneDefinitionDocument;
}

export type UpsertSceneDefinitionResponse = SceneId;

export interface RemoveSceneDefinitionRequest {
  sceneId: string;
}

export type RemoveSceneDefinitionResponse = SceneId;

export type GetHomepageSceneIdsRequest = undefined;

export type GetHomepageSceneIdsResponse = HomepageSceneCuration;

export type SetHomepageSceneIdsRequest = HomepageSceneCurationRequest;

export type SetHomepageSceneIdsResponse = HomepageSceneCuration;

type MutableRecord = Record<string, unknown>;
type OperationInvoker = (...args: unknown[]) => Promise<unknown>;

function buildUrl(addressTemplate: string, parameters: readonly OperationParameterDescriptor[], payload: unknown)
{
  const values = payload && typeof payload === 'object' ? payload : {};
  const pathParameters = (parameters || []).filter((parameter) => parameter?.sourceKind === 'path');
  const queryParameters = (parameters || []).filter((parameter) => parameter?.sourceKind === 'query');

  let path = String(addressTemplate || '');
  for (const parameter of pathParameters)
  {
    const fieldName = parameter.payloadField || parameter.sourceName;
    const rawValue = values[fieldName];
    path = path.replace(`{${parameter.sourceName}}`, encodeURIComponent(String(rawValue ?? '')));
  }

  const search = new URLSearchParams();
  for (const parameter of queryParameters)
  {
    const fieldName = parameter.payloadField || parameter.sourceName;
    const rawValue = values[fieldName];
    if (rawValue === undefined || rawValue === null || rawValue === '')
    {
      continue;
    }

    search.set(parameter.sourceName, String(rawValue));
  }

  const query = search.toString();
  return query ? `${path}?${query}` : path;
}

function buildRequestBody(operation: OperationDescriptor, payload: unknown)
{
  if (!operation?.bodyFields?.length)
  {
    return payload ?? {};
  }

  const values = payload && typeof payload === 'object' ? (payload as MutableRecord) : {};
  const body: MutableRecord = {};
  for (const fieldName of operation.bodyFields)
  {
    if (Object.prototype.hasOwnProperty.call(values, fieldName))
    {
      body[fieldName] = values[fieldName];
    }
  }
  return body;
}

async function readResponse(response: Response): Promise<unknown>
{
  if (response.status === 204)
  {
    return null;
  }

  const contentType = response.headers?.get?.('content-type') || '';
  if (contentType.includes('application/json') || (!contentType && typeof response.json === 'function'))
  {
    return response.json();
  }

  return response.text();
}

function assignOperation(root: MutableRecord, proxyPath: string, invoker: OperationInvoker)
{
  const segments = String(proxyPath || '').split('.').filter(Boolean);
  if (segments.length === 0)
  {
    return;
  }

  let cursor = root;
  for (let index = 0; index < segments.length - 1; index += 1)
  {
    const segment = segments[index];
    const nextCursor = cursor[segment];
    if (!nextCursor || typeof nextCursor !== 'object')
    {
      cursor[segment] = {};
    }

    cursor = cursor[segment] as MutableRecord;
  }

  cursor[segments[segments.length - 1]] = invoker;
}

export class GeneratedApiClient
{
  readonly fetchImpl: typeof fetch;

  constructor(options: GeneratedApiClientOptions = {})
  {
    this.fetchImpl = options.fetchImpl || globalThis.fetch?.bind(globalThis);
    if (typeof this.fetchImpl !== 'function')
    {
      throw new Error('createApi requires a fetch implementation.');
    }

    for (const operation of Object.values(operationCatalog))
    {
      const operationInvoker = (this as unknown as Record<string, OperationInvoker>)[operation.operationId];
      assignOperation(this as MutableRecord, operation.proxyPath, operationInvoker.bind(this));
    }
  }

  async _invokeOperation<TResponse, TPayload = undefined>(operation: OperationDescriptor, payload?: TPayload)
  {
    const method = String(operation.bindingKind || 'rest.GET').split('.').pop() || 'GET';
    const url = buildUrl(operation.addressTemplate, operation.parameters, payload);
    const init: RequestInit = {
      method,
      headers: {
        Accept: 'application/json',
      },
    };

    if (operation.bodyFields?.length)
    {
      init.headers['Content-Type'] = 'application/json';
      init.body = JSON.stringify(buildRequestBody(operation, payload));
    }

    const response = await this.fetchImpl(url, init);
    if (!response.ok)
    {
      let detail = '';
      try
      {
        const body = await readResponse(response);
        detail = typeof body === 'string' ? body : JSON.stringify(body);
      }
      catch
      {
        detail = '';
      }

      const error = new Error(`${method} ${url} -> HTTP ${response.status}${detail ? `: ${detail}` : ''}`) as Error & { status?: number };
      error.status = response.status;
      throw error;
    }

    return readResponse(response) as Promise<TResponse>;
  }

  async getOpenApiDocument()
  {
    return this._invokeOperation<GetOpenApiDocumentResponse>(operationCatalog.getOpenApiDocument);
  }

  async getRenderingOutputCapabilities()
  {
    return this._invokeOperation<GetRenderingOutputCapabilitiesResponse>(operationCatalog.getRenderingOutputCapabilities);
  }

  async getRenderingOutputs()
  {
    return this._invokeOperation<GetRenderingOutputsResponse>(operationCatalog.getRenderingOutputs);
  }

  async addRenderingOutput(payload: AddRenderingOutputRequest | undefined = undefined)
  {
    return this._invokeOperation<AddRenderingOutputResponse, AddRenderingOutputRequest>(operationCatalog.addRenderingOutput, payload);
  }

  async getRenderingOutput(payload: GetRenderingOutputRequest)
  {
    return this._invokeOperation<GetRenderingOutputResponse, GetRenderingOutputRequest>(operationCatalog.getRenderingOutput, payload);
  }

  async removeRenderingOutput(payload: RemoveRenderingOutputRequest)
  {
    return this._invokeOperation<RemoveRenderingOutputResponse, RemoveRenderingOutputRequest>(operationCatalog.removeRenderingOutput, payload);
  }

  async getRenderingSegmentDefinition(payload: GetRenderingSegmentDefinitionRequest)
  {
    return this._invokeOperation<GetRenderingSegmentDefinitionResponse, GetRenderingSegmentDefinitionRequest>(operationCatalog.getRenderingSegmentDefinition, payload);
  }

  async removeRenderingSegmentDefinition(payload: RemoveRenderingSegmentDefinitionRequest)
  {
    return this._invokeOperation<RemoveRenderingSegmentDefinitionResponse, RemoveRenderingSegmentDefinitionRequest>(operationCatalog.removeRenderingSegmentDefinition, payload);
  }

  async addRenderingSegmentDefinition(payload: AddRenderingSegmentDefinitionRequest | undefined = undefined)
  {
    return this._invokeOperation<AddRenderingSegmentDefinitionResponse, AddRenderingSegmentDefinitionRequest>(operationCatalog.addRenderingSegmentDefinition, payload);
  }

  async getRenderingSegmentsOverview()
  {
    return this._invokeOperation<GetRenderingSegmentsOverviewResponse>(operationCatalog.getRenderingSegmentsOverview);
  }

  async getSystemStatus()
  {
    return this._invokeOperation<GetSystemStatusResponse>(operationCatalog.getSystemStatus);
  }

  async setSystemState(payload: SetSystemStateRequest | undefined = undefined)
  {
    return this._invokeOperation<SetSystemStateResponse, SetSystemStateRequest>(operationCatalog.setSystemState, payload);
  }

  async getHardwareSnapshot()
  {
    return this._invokeOperation<GetHardwareSnapshotResponse>(operationCatalog.getHardwareSnapshot);
  }

  async getEffectCatalog()
  {
    return this._invokeOperation<GetEffectCatalogResponse>(operationCatalog.getEffectCatalog);
  }

  async getPaletteCatalog()
  {
    return this._invokeOperation<GetPaletteCatalogResponse>(operationCatalog.getPaletteCatalog);
  }

  async listStoppedPalettes()
  {
    return this._invokeOperation<ListStoppedPalettesResponse>(operationCatalog.listStoppedPalettes);
  }

  async getStoppedPalette(payload: GetStoppedPaletteRequest)
  {
    return this._invokeOperation<GetStoppedPaletteResponse, GetStoppedPaletteRequest>(operationCatalog.getStoppedPalette, payload);
  }

  async upsertStoppedPalette(payload: UpsertStoppedPaletteRequest)
  {
    return this._invokeOperation<UpsertStoppedPaletteResponse, UpsertStoppedPaletteRequest>(operationCatalog.upsertStoppedPalette, payload);
  }

  async removeStoppedPalette(payload: RemoveStoppedPaletteRequest)
  {
    return this._invokeOperation<RemoveStoppedPaletteResponse, RemoveStoppedPaletteRequest>(operationCatalog.removeStoppedPalette, payload);
  }

  async getHomepagePaletteCuration()
  {
    return this._invokeOperation<GetHomepagePaletteCurationResponse>(operationCatalog.getHomepagePaletteCuration);
  }

  async setHomepagePaletteCuration(payload: SetHomepagePaletteCurationRequest | undefined = undefined)
  {
    return this._invokeOperation<SetHomepagePaletteCurationResponse, SetHomepagePaletteCurationRequest>(operationCatalog.setHomepagePaletteCuration, payload);
  }

  async listPresetKeys(payload: ListPresetKeysRequest | undefined = undefined)
  {
    return this._invokeOperation<ListPresetKeysResponse, ListPresetKeysRequest>(operationCatalog.listPresetKeys, payload);
  }

  async getPresetValue(payload: GetPresetValueRequest)
  {
    return this._invokeOperation<GetPresetValueResponse, GetPresetValueRequest>(operationCatalog.getPresetValue, payload);
  }

  async setPresetValue(payload: SetPresetValueRequest)
  {
    return this._invokeOperation<SetPresetValueResponse, SetPresetValueRequest>(operationCatalog.setPresetValue, payload);
  }

  async removePresetValue(payload: RemovePresetValueRequest)
  {
    return this._invokeOperation<RemovePresetValueResponse, RemovePresetValueRequest>(operationCatalog.removePresetValue, payload);
  }

  async listScenes()
  {
    return this._invokeOperation<ListScenesResponse>(operationCatalog.listScenes);
  }

  async getSceneDefinition(payload: GetSceneDefinitionRequest)
  {
    return this._invokeOperation<GetSceneDefinitionResponse, GetSceneDefinitionRequest>(operationCatalog.getSceneDefinition, payload);
  }

  async upsertSceneDefinition(payload: UpsertSceneDefinitionRequest)
  {
    return this._invokeOperation<UpsertSceneDefinitionResponse, UpsertSceneDefinitionRequest>(operationCatalog.upsertSceneDefinition, payload);
  }

  async removeSceneDefinition(payload: RemoveSceneDefinitionRequest)
  {
    return this._invokeOperation<RemoveSceneDefinitionResponse, RemoveSceneDefinitionRequest>(operationCatalog.removeSceneDefinition, payload);
  }

  async getHomepageSceneIds()
  {
    return this._invokeOperation<GetHomepageSceneIdsResponse>(operationCatalog.getHomepageSceneIds);
  }

  async setHomepageSceneIds(payload: SetHomepageSceneIdsRequest | undefined = undefined)
  {
    return this._invokeOperation<SetHomepageSceneIdsResponse, SetHomepageSceneIdsRequest>(operationCatalog.setHomepageSceneIds, payload);
  }
}

export async function createGeneratedApi(options: GeneratedApiClientOptions = {})
{
  return new GeneratedApiClient(options);
}

export default { GeneratedApiClient, createGeneratedApi, operationCatalog };
