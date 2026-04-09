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
    "bodyFields": [
      "id",
      "ttl",
      "en",
      "tp",
      "drv",
      "len",
      "rev",
      "inv",
      "igm",
      "gam",
      "awl",
      "ord",
      "pcm",
      "tim",
      "idh",
      "pin",
      "pins",
      "pio",
      "freq",
      "prov",
      "chan",
      "px"
    ]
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
    "bodyFields": [
      "title",
      "segmentKey",
      "curated",
      "runs"
    ]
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
    "bodyFields": [
      "action",
      "brightness"
    ]
  },
  "getHardwareSnapshot": {
    "operationId": "getHardwareSnapshot",
    "proxyPath": "getHardwareSnapshot",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/hardware",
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
    "bodyFields": [
      "id",
      "displayName",
      "stops"
    ]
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
    "bodyFields": [
      "paletteIds"
    ]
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
    "bodyFields": [
      "schemaVersion",
      "kind",
      "id",
      "displayName",
      "description",
      "tags",
      "version",
      "abstractParameters",
      "stages"
    ]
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
    "bodyFields": [
      "sceneIds"
    ]
  }
} as const satisfies Record<string, OperationDescriptor>;

export type GetOpenApiDocumentRequest = undefined;

export type GetOpenApiDocumentResponse = null;

export type GetRenderingOutputCapabilitiesRequest = undefined;

export interface GetRenderingOutputCapabilitiesResponseItem {
  type: string;
  description: string;
  configSchema: unknown;
  resourceHints: Array<string>;
}

export type GetRenderingOutputCapabilitiesResponse = Array<GetRenderingOutputCapabilitiesResponseItem>;

export type GetRenderingOutputsRequest = undefined;

export interface GetRenderingOutputsResponseItemTimOption1 {
  tah: number;
  tal: number;
  tbh: number;
  tbl: number;
  rst: number;
  cad: number;
}

export interface GetRenderingOutputsResponseItemChanOption1 {
  r?: (number|null);
  g?: (number|null);
  b?: (number|null);
  w?: (number|null);
  c?: (number|null);
}

export interface GetRenderingOutputsResponseItem {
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
  tim?: (GetRenderingOutputsResponseItemTimOption1|null);
  idh?: (boolean|null);
  pin?: (number|null);
  pins?: (Array<number>|null);
  pio?: (number|null);
  freq?: (number|null);
  prov?: (string|null);
  chan?: (GetRenderingOutputsResponseItemChanOption1|null);
  px?: (boolean|null);
}

export type GetRenderingOutputsResponse = Array<GetRenderingOutputsResponseItem>;

export interface AddRenderingOutputRequestTimOption1 {
  tah: number;
  tal: number;
  tbh: number;
  tbl: number;
  rst: number;
  cad: number;
}

export interface AddRenderingOutputRequestChanOption1 {
  r?: (number|null);
  g?: (number|null);
  b?: (number|null);
  w?: (number|null);
  c?: (number|null);
}

export interface AddRenderingOutputRequest {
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
  tim?: (AddRenderingOutputRequestTimOption1|null);
  idh?: (boolean|null);
  pin?: (number|null);
  pins?: (Array<number>|null);
  pio?: (number|null);
  freq?: (number|null);
  prov?: (string|null);
  chan?: (AddRenderingOutputRequestChanOption1|null);
  px?: (boolean|null);
}

export type AddRenderingOutputResponse = string;

export interface GetRenderingOutputRequest {
  outputKey: string;
}

export interface GetRenderingOutputResponseTimOption1 {
  tah: number;
  tal: number;
  tbh: number;
  tbl: number;
  rst: number;
  cad: number;
}

export interface GetRenderingOutputResponseChanOption1 {
  r?: (number|null);
  g?: (number|null);
  b?: (number|null);
  w?: (number|null);
  c?: (number|null);
}

export interface GetRenderingOutputResponse {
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
  tim?: (GetRenderingOutputResponseTimOption1|null);
  idh?: (boolean|null);
  pin?: (number|null);
  pins?: (Array<number>|null);
  pio?: (number|null);
  freq?: (number|null);
  prov?: (string|null);
  chan?: (GetRenderingOutputResponseChanOption1|null);
  px?: (boolean|null);
}

export interface RemoveRenderingOutputRequest {
  outputKey: string;
}

export type RemoveRenderingOutputResponse = string;

export interface GetRenderingSegmentDefinitionRequest {
  segmentKey: string;
}

export interface GetRenderingSegmentDefinitionResponseRunsItem {
  outputKey: string;
  pixelStart: number;
  pixelLength: number;
}

export interface GetRenderingSegmentDefinitionResponse {
  title: string;
  segmentKey: string;
  curated: boolean;
  runs: Array<GetRenderingSegmentDefinitionResponseRunsItem>;
}

export interface RemoveRenderingSegmentDefinitionRequest {
  segmentKey: string;
}

export type RemoveRenderingSegmentDefinitionResponse = string;

export interface AddRenderingSegmentDefinitionRequestRunsItem {
  outputKey: string;
  pixelStart: number;
  pixelLength: number;
}

export interface AddRenderingSegmentDefinitionRequest {
  title: string;
  segmentKey: string;
  curated: boolean;
  runs: Array<AddRenderingSegmentDefinitionRequestRunsItem>;
}

export type AddRenderingSegmentDefinitionResponse = string;

export type GetRenderingSegmentsOverviewRequest = undefined;

export interface GetRenderingSegmentsOverviewResponseItemSegmentRunsItem {
  outputKey: string;
  pixelStart: number;
  pixelLength: number;
}

export interface GetRenderingSegmentsOverviewResponseItemSegment {
  title: string;
  segmentKey: string;
  curated: boolean;
  runs: Array<GetRenderingSegmentsOverviewResponseItemSegmentRunsItem>;
}

export interface GetRenderingSegmentsOverviewResponseItem {
  segment: GetRenderingSegmentsOverviewResponseItemSegment;
  active: boolean;
}

export type GetRenderingSegmentsOverviewResponse = Array<GetRenderingSegmentsOverviewResponseItem>;

export type GetSystemStatusRequest = undefined;

export interface GetSystemStatusResponse {
  power: boolean;
  brightness: number;
  maxBrightness: number;
  lifecycleState: string;
  ready: boolean;
  degraded: boolean;
  millisecondsPerTick: number;
  degradedReasons: Array<string>;
}

export interface SetSystemStateRequest {
  action: ('brightness'|'shutdown'|'reboot');
  brightness?: (number|null);
}

export interface SetSystemStateResponse {
  outcome: ('updated'|'accepted'|'invalid_request'|'conflict');
  stateVersion: number;
  previousStateVersion?: (number|null);
}

export type GetHardwareSnapshotRequest = undefined;

export interface GetHardwareSnapshotResponseResourcePoolsItem {
  resourceType: string;
  totalCount: number;
  allocatedCount: number;
  availableCount: number;
  individuallyAddressable: boolean;
}

export interface GetHardwareSnapshotResponseAllocationsItem {
  resourceType: string;
  index: number;
  owner: string;
  ownerKey: string;
  purpose: string;
}

export interface GetHardwareSnapshotResponse {
  resourcePools: Array<GetHardwareSnapshotResponseResourcePoolsItem>;
  allocations: Array<GetHardwareSnapshotResponseAllocationsItem>;
}

export type ListStoppedPalettesRequest = undefined;

export interface ListStoppedPalettesResponseItem {
  id: string;
  displayName: string;
  stops: string;
}

export type ListStoppedPalettesResponse = Array<ListStoppedPalettesResponseItem>;

export interface GetStoppedPaletteRequest {
  paletteId: string;
}

export interface GetStoppedPaletteResponse {
  id: string;
  displayName: string;
  stops: string;
}

export interface UpsertStoppedPaletteRequest {
  paletteId: string;
  id: string;
  displayName: string;
  stops: string;
}

export type UpsertStoppedPaletteResponse = string;

export interface RemoveStoppedPaletteRequest {
  paletteId: string;
}

export type RemoveStoppedPaletteResponse = string;

export type GetHomepagePaletteCurationRequest = undefined;

export type GetHomepagePaletteCurationResponse = Array<string>;

export interface SetHomepagePaletteCurationRequest {
  paletteIds: Array<string>;
}

export type SetHomepagePaletteCurationResponse = Array<string>;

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

export interface ListScenesResponseItemAbstractParametersItemChoicesItem {
  displayName: string;
  value: (number|string);
}

export interface ListScenesResponseItemAbstractParametersItem {
  id: string;
  displayName: string;
  type: ('Slider'|'Toggle'|'Select'|'Lookup');
  minValue?: (number|null);
  maxValue?: (number|null);
  defaultValue?: (number|null);
  choices: Array<ListScenesResponseItemAbstractParametersItemChoicesItem>;
  defaultChoice?: (number|null);
  builtInType?: (string|null);
  unit?: (string|null);
  icon?: (string|null);
}

export interface ListScenesResponseItemStagesItemParametersItemValueOption2 {
  expr: string;
}

export interface ListScenesResponseItemStagesItemParametersItemValueOption3 {
  ref: string;
}

export interface ListScenesResponseItemStagesItemParametersItem {
  parameterId: string;
  value: ((number|boolean|string)|ListScenesResponseItemStagesItemParametersItemValueOption2|ListScenesResponseItemStagesItemParametersItemValueOption3);
}

export interface ListScenesResponseItemStagesItem {
  stageIndex: number;
  effectId: string;
  parameters: Array<ListScenesResponseItemStagesItemParametersItem>;
}

export interface ListScenesResponseItem {
  schemaVersion: number;
  kind: string;
  id: string;
  displayName: string;
  description: string;
  tags: Array<string>;
  version: number;
  abstractParameters: Array<ListScenesResponseItemAbstractParametersItem>;
  stages: Array<ListScenesResponseItemStagesItem>;
}

export type ListScenesResponse = Array<ListScenesResponseItem>;

export interface GetSceneDefinitionRequest {
  sceneId: string;
}

export interface GetSceneDefinitionResponseAbstractParametersItemChoicesItem {
  displayName: string;
  value: (number|string);
}

export interface GetSceneDefinitionResponseAbstractParametersItem {
  id: string;
  displayName: string;
  type: ('Slider'|'Toggle'|'Select'|'Lookup');
  minValue?: (number|null);
  maxValue?: (number|null);
  defaultValue?: (number|null);
  choices: Array<GetSceneDefinitionResponseAbstractParametersItemChoicesItem>;
  defaultChoice?: (number|null);
  builtInType?: (string|null);
  unit?: (string|null);
  icon?: (string|null);
}

export interface GetSceneDefinitionResponseStagesItemParametersItemValueOption2 {
  expr: string;
}

export interface GetSceneDefinitionResponseStagesItemParametersItemValueOption3 {
  ref: string;
}

export interface GetSceneDefinitionResponseStagesItemParametersItem {
  parameterId: string;
  value: ((number|boolean|string)|GetSceneDefinitionResponseStagesItemParametersItemValueOption2|GetSceneDefinitionResponseStagesItemParametersItemValueOption3);
}

export interface GetSceneDefinitionResponseStagesItem {
  stageIndex: number;
  effectId: string;
  parameters: Array<GetSceneDefinitionResponseStagesItemParametersItem>;
}

export interface GetSceneDefinitionResponse {
  schemaVersion: number;
  kind: string;
  id: string;
  displayName: string;
  description: string;
  tags: Array<string>;
  version: number;
  abstractParameters: Array<GetSceneDefinitionResponseAbstractParametersItem>;
  stages: Array<GetSceneDefinitionResponseStagesItem>;
}

export interface UpsertSceneDefinitionRequestAbstractParametersItemChoicesItem {
  displayName: string;
  value: (number|string);
}

export interface UpsertSceneDefinitionRequestAbstractParametersItem {
  id: string;
  displayName: string;
  type: ('Slider'|'Toggle'|'Select'|'Lookup');
  minValue?: (number|null);
  maxValue?: (number|null);
  defaultValue?: (number|null);
  choices: Array<UpsertSceneDefinitionRequestAbstractParametersItemChoicesItem>;
  defaultChoice?: (number|null);
  builtInType?: (string|null);
  unit?: (string|null);
  icon?: (string|null);
}

export interface UpsertSceneDefinitionRequestStagesItemParametersItemValueOption2 {
  expr: string;
}

export interface UpsertSceneDefinitionRequestStagesItemParametersItemValueOption3 {
  ref: string;
}

export interface UpsertSceneDefinitionRequestStagesItemParametersItem {
  parameterId: string;
  value: ((number|boolean|string)|UpsertSceneDefinitionRequestStagesItemParametersItemValueOption2|UpsertSceneDefinitionRequestStagesItemParametersItemValueOption3);
}

export interface UpsertSceneDefinitionRequestStagesItem {
  stageIndex: number;
  effectId: string;
  parameters: Array<UpsertSceneDefinitionRequestStagesItemParametersItem>;
}

export interface UpsertSceneDefinitionRequest {
  sceneId: string;
  schemaVersion: number;
  kind: string;
  id: string;
  displayName: string;
  description: string;
  tags: Array<string>;
  version: number;
  abstractParameters: Array<UpsertSceneDefinitionRequestAbstractParametersItem>;
  stages: Array<UpsertSceneDefinitionRequestStagesItem>;
}

export type UpsertSceneDefinitionResponse = string;

export interface RemoveSceneDefinitionRequest {
  sceneId: string;
}

export type RemoveSceneDefinitionResponse = string;

export type GetHomepageSceneIdsRequest = undefined;

export type GetHomepageSceneIdsResponse = Array<string>;

export interface SetHomepageSceneIdsRequest {
  sceneIds: Array<string>;
}

export type SetHomepageSceneIdsResponse = Array<string>;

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

  async addRenderingOutput(payload: AddRenderingOutputRequest)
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

  async addRenderingSegmentDefinition(payload: AddRenderingSegmentDefinitionRequest)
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

  async setSystemState(payload: SetSystemStateRequest)
  {
    return this._invokeOperation<SetSystemStateResponse, SetSystemStateRequest>(operationCatalog.setSystemState, payload);
  }

  async getHardwareSnapshot()
  {
    return this._invokeOperation<GetHardwareSnapshotResponse>(operationCatalog.getHardwareSnapshot);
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

  async setHomepagePaletteCuration(payload: SetHomepagePaletteCurationRequest)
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

  async setHomepageSceneIds(payload: SetHomepageSceneIdsRequest)
  {
    return this._invokeOperation<SetHomepageSceneIdsResponse, SetHomepageSceneIdsRequest>(operationCatalog.setHomepageSceneIds, payload);
  }
}

export async function createGeneratedApi(options: GeneratedApiClientOptions = {})
{
  return new GeneratedApiClient(options);
}

export default { GeneratedApiClient, createGeneratedApi, operationCatalog };
