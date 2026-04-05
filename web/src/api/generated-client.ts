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
  "getSystemRuntimeStatus": {
    "operationId": "getSystemRuntimeStatus",
    "proxyPath": "getSystemRuntimeStatus",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/runtime",
    "parameters": [],
    "bodyFields": []
  },
  "getSystemHardware": {
    "operationId": "getSystemHardware",
    "proxyPath": "getSystemHardware",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/hardware",
    "parameters": [],
    "bodyFields": []
  },
  "setSystemGlobalBrightness": {
    "operationId": "setSystemGlobalBrightness",
    "proxyPath": "setSystemGlobalBrightness",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/system/global-light/brightness",
    "parameters": [],
    "bodyFields": [
      "brightness"
    ]
  },
  "requestSystemReboot": {
    "operationId": "requestSystemReboot",
    "proxyPath": "requestSystemReboot",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/system/reboot",
    "parameters": [],
    "bodyFields": []
  },
  "requestSystemRuntimeShutdown": {
    "operationId": "requestSystemRuntimeShutdown",
    "proxyPath": "requestSystemRuntimeShutdown",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/system/runtime/shutdown",
    "parameters": [],
    "bodyFields": []
  },
  "getPresetKeys": {
    "operationId": "getPresetKeys",
    "proxyPath": "getPresetKeys",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/presets/keys",
    "parameters": [
      {
        "sourceKind": "query",
        "sourceName": "startsWith",
        "payloadField": "startsWith"
      }
    ],
    "bodyFields": []
  },
  "discardRenderingDraft": {
    "operationId": "discardRenderingDraft",
    "proxyPath": "discardRenderingDraft",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/draft/discard",
    "parameters": [],
    "bodyFields": []
  },
  "applyRenderingDraft": {
    "operationId": "applyRenderingDraft",
    "proxyPath": "applyRenderingDraft",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/draft/apply",
    "parameters": [],
    "bodyFields": []
  },
  "setRenderingSegmentEffectStage": {
    "operationId": "setRenderingSegmentEffectStage",
    "proxyPath": "setRenderingSegmentEffectStage",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}/effect-stages/{stageIndex}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      },
      {
        "sourceKind": "path",
        "sourceName": "stageIndex",
        "payloadField": "stageIndex"
      }
    ],
    "bodyFields": [
      "effectStage"
    ]
  },
  "removeRenderingSegmentEffectStage": {
    "operationId": "removeRenderingSegmentEffectStage",
    "proxyPath": "removeRenderingSegmentEffectStage",
    "bindingKind": "rest.DELETE",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}/effect-stages/{stageIndex}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      },
      {
        "sourceKind": "path",
        "sourceName": "stageIndex",
        "payloadField": "stageIndex"
      }
    ],
    "bodyFields": []
  },
  "replaceRenderingSegmentEffectStages": {
    "operationId": "replaceRenderingSegmentEffectStages",
    "proxyPath": "replaceRenderingSegmentEffectStages",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}/effect-stages",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
    "bodyFields": [
      "effectStages"
    ]
  },
  "getPaletteCatalog": {
    "operationId": "getPaletteCatalog",
    "proxyPath": "getPaletteCatalog",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes",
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
      "output"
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
  "getRenderingSegmentState": {
    "operationId": "getRenderingSegmentState",
    "proxyPath": "getRenderingSegmentState",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
    "bodyFields": []
  },
  "upsertRenderingSegmentState": {
    "operationId": "upsertRenderingSegmentState",
    "proxyPath": "upsertRenderingSegmentState",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
    "bodyFields": []
  },
  "removeRenderingSegmentState": {
    "operationId": "removeRenderingSegmentState",
    "proxyPath": "removeRenderingSegmentState",
    "bindingKind": "rest.DELETE",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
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
  "setRenderingSegmentRenderMode": {
    "operationId": "setRenderingSegmentRenderMode",
    "proxyPath": "setRenderingSegmentRenderMode",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}/render-mode",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
    "bodyFields": [
      "renderMode"
    ]
  },
  "getRenderingOutputCapabilities": {
    "operationId": "getRenderingOutputCapabilities",
    "proxyPath": "getRenderingOutputCapabilities",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/output-capabilities",
    "parameters": [],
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
  "getPresetValue": {
    "operationId": "getPresetValue",
    "proxyPath": "getPresetValue",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/presets/value",
    "parameters": [
      {
        "sourceKind": "query",
        "sourceName": "presetKey",
        "payloadField": "presetKey"
      }
    ],
    "bodyFields": []
  },
  "setPresetValue": {
    "operationId": "setPresetValue",
    "proxyPath": "setPresetValue",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/presets/value",
    "parameters": [],
    "bodyFields": [
      "key",
      "value"
    ]
  },
  "removePresetValue": {
    "operationId": "removePresetValue",
    "proxyPath": "removePresetValue",
    "bindingKind": "rest.DELETE",
    "addressTemplate": "/api/presets/value",
    "parameters": [
      {
        "sourceKind": "query",
        "sourceName": "key",
        "payloadField": "key"
      }
    ],
    "bodyFields": []
  },
  "setRenderingSegmentPalette": {
    "operationId": "setRenderingSegmentPalette",
    "proxyPath": "setRenderingSegmentPalette",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}/palette",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
    "bodyFields": [
      "paletteSource",
      "paletteParameters"
    ]
  },
  "getRenderingSegmentStates": {
    "operationId": "getRenderingSegmentStates",
    "proxyPath": "getRenderingSegmentStates",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segment-states",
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
  "setSystemGlobalLightPower": {
    "operationId": "setSystemGlobalLightPower",
    "proxyPath": "setSystemGlobalLightPower",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/system/global-light/power",
    "parameters": [],
    "bodyFields": [
      "state"
    ]
  },
  "addRenderingSegmentDefinition": {
    "operationId": "addRenderingSegmentDefinition",
    "proxyPath": "addRenderingSegmentDefinition",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/segment-definitions",
    "parameters": [],
    "bodyFields": [
      "segment"
    ]
  },
  "setRenderingSegmentEnabled": {
    "operationId": "setRenderingSegmentEnabled",
    "proxyPath": "setRenderingSegmentEnabled",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}/enabled",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
    "bodyFields": [
      "enabled"
    ]
  },
  "getSystemGlobalLight": {
    "operationId": "getSystemGlobalLight",
    "proxyPath": "getSystemGlobalLight",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/global-light",
    "parameters": [],
    "bodyFields": []
  },
  "setRenderingSegmentDisplay": {
    "operationId": "setRenderingSegmentDisplay",
    "proxyPath": "setRenderingSegmentDisplay",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/rendering/segment-states/{segmentKey}/display",
    "parameters": [
      {
        "sourceKind": "path",
        "sourceName": "segmentKey",
        "payloadField": "segmentKey"
      }
    ],
    "bodyFields": [
      "colors"
    ]
  }
} as const satisfies Record<string, OperationDescriptor>;

export interface ProblemResponse {
  code: string;
  message: string;
}

export interface AcceptedEnvelope {
  schemaVersion: number;
  outcome: 'accepted';
  stateVersion?: number;
  previousStateVersion?: number;
}

export interface MutationEnvelope {
  schemaVersion: number;
  outcome: ('created'|'updated'|'deleted'|'applied'|'discarded'|'noChange');
  stateVersion: number;
  previousStateVersion?: number;
}

export type ScalarValue = (string|number|number|boolean|Record<string, unknown>|Array<unknown>|null);

export interface NamedValue {
  id: string;
  value: ScalarValue;
}

export type OutputConfig = Record<string, unknown>;

export interface OutputDefinition {
  outputKey: string;
  title: string;
  type: string;
  length: number;
  config: OutputConfig;
}

export interface OutputDefinitionRequest {
  output: OutputDefinition;
}

export interface OutputsResponse {
  schemaVersion: number;
  stateVersion: number;
  outputs: Array<OutputDefinition>;
}

export interface OutputResponse {
  schemaVersion: number;
  stateVersion: number;
  output: OutputDefinition;
}

export interface SegmentRun {
  outputKey: string;
  pixelStart: number;
  pixelLength: number;
}

export interface SegmentDefinition {
  segmentKey: string;
  title: string;
  runs: Array<SegmentRun>;
}

export interface SegmentDefinitionRequest {
  segment: SegmentDefinition;
}

export interface SegmentDefinitionResponse {
  schemaVersion: number;
  stateVersion: number;
  segment: SegmentDefinition;
}

export interface ConfiguredRenderEffectStage {
  effectId: string;
  enabled: boolean;
  parameters: Array<NamedValue>;
}

export interface SegmentState {
  segmentKey: string;
  enabled: boolean;
  renderMode: ('off'|'effect'|'external');
  paletteSource: string;
  paletteParameters: Array<NamedValue>;
  effectStages: Array<ConfiguredRenderEffectStage>;
}

export interface SegmentStateResponse {
  schemaVersion: number;
  stateVersion: number;
  segment: SegmentState;
}

export interface SegmentStatesResponse {
  schemaVersion: number;
  stateVersion: number;
  segments: Array<SegmentState>;
}

export interface SegmentsOverviewItem {
  segment: SegmentDefinition;
  active: boolean;
  activeState?: SegmentState;
}

export interface SegmentsOverviewResponse {
  schemaVersion: number;
  stateVersion: number;
  segments: Array<SegmentsOverviewItem>;
}

export interface OutputCapability {
  type: string;
  description: string;
  configSchema: Record<string, unknown>;
  resourceHints: Array<string>;
}

export interface OutputCapabilitiesResponse {
  schemaVersion: number;
  capabilityVersion: number;
  capabilities: Array<OutputCapability>;
}

export interface SegmentRenderModeRequest {
  renderMode: ('off'|'effect'|'external');
}

export interface SegmentEnabledRequest {
  enabled: boolean;
}

export interface SegmentPaletteRequest {
  paletteSource: string;
  paletteParameters: Array<NamedValue>;
}

export interface SegmentDisplayRequest {
  colors: string;
}

export interface SegmentEffectStagesRequest {
  effectStages: Array<ConfiguredRenderEffectStage>;
}

export interface SegmentEffectStageRequest {
  effectStage: ConfiguredRenderEffectStage;
}

export interface EffectParameterOption {
  id: string;
  displayName: string;
}

export interface EffectParameterDescriptor {
  id: string;
  displayName: string;
  icon: string;
  valueType: string;
  controlType: string;
  initialValue: ScalarValue;
  minValue: ScalarValue;
  maxValue: ScalarValue;
  options: Array<EffectParameterOption>;
  unit?: string;
}

export interface EffectCatalogEntry {
  id: string;
  displayName: string;
  sourceModule: string;
  description: string;
  tags: Array<string>;
  parameters: Array<EffectParameterDescriptor>;
}

export interface EffectCatalogResponse {
  schemaVersion: number;
  stateVersion: number;
  catalogVersion: number;
  effects: Array<EffectCatalogEntry>;
}

export interface PaletteCatalogEntry {
  id: string;
  displayName: string;
  parameters: Array<EffectParameterDescriptor>;
}

export interface PaletteCatalogResponse {
  schemaVersion: number;
  stateVersion: number;
  palettes: Array<PaletteCatalogEntry>;
}

export interface PresetKeysResponse {
  schemaVersion: number;
  stateVersion: number;
  keys: Array<string>;
}

export interface PresetValueResponse {
  schemaVersion: number;
  stateVersion: number;
  key: string;
  found: boolean;
  value: (string|null);
}

export interface PresetMutationRequest {
  key: string;
  value: ScalarValue;
}

export interface PresetMutationResponse {
  schemaVersion: number;
  stateVersion: number;
  key: string;
}

export interface RuntimeStatusResponse {
  schemaVersion: number;
  stateVersion: number;
  lifecycleState: string;
  ready: boolean;
  degraded: boolean;
  millisecondsPerTick: number;
  degradedReasons: Array<string>;
}

export interface BrightnessRange {
  min: number;
  max: number;
}

export interface GlobalLightSnapshot {
  schemaVersion: number;
  stateVersion: number;
  power: ('on'|'off');
  brightness: number;
  brightnessRange: BrightnessRange;
}

export interface GlobalLightPowerRequest {
  state: ('on'|'off');
}

export interface GlobalBrightnessRequest {
  brightness: number;
}

export interface HardwareResourcePool {
  resourceType: string;
  totalCount: number;
  allocatedCount: number;
  availableCount: number;
  individuallyAddressable: boolean;
}

export interface HardwareAllocation {
  resourceType: string;
  index: number;
  owner: string;
  ownerKey: string;
  purpose: string;
}

export interface HardwareSnapshotResponse {
  schemaVersion: number;
  stateVersion: number;
  resourcePools: Array<HardwareResourcePool>;
  allocations: Array<HardwareAllocation>;
}

export type GetOpenApiDocumentRequest = undefined;

export type GetOpenApiDocumentResponse = null;

export type GetSystemRuntimeStatusRequest = undefined;

export type GetSystemRuntimeStatusResponse = RuntimeStatusResponse;

export type GetSystemHardwareRequest = undefined;

export type GetSystemHardwareResponse = HardwareSnapshotResponse;

export type SetSystemGlobalBrightnessRequest = GlobalBrightnessRequest;

export type SetSystemGlobalBrightnessResponse = GlobalLightSnapshot;

export type RequestSystemRebootRequest = undefined;

export type RequestSystemRebootResponse = AcceptedEnvelope;

export type RequestSystemRuntimeShutdownRequest = undefined;

export type RequestSystemRuntimeShutdownResponse = AcceptedEnvelope;

export interface GetPresetKeysRequest {
  startsWith?: string;
}

export type GetPresetKeysResponse = PresetKeysResponse;

export type DiscardRenderingDraftRequest = undefined;

export type DiscardRenderingDraftResponse = MutationEnvelope;

export type ApplyRenderingDraftRequest = undefined;

export type ApplyRenderingDraftResponse = MutationEnvelope;

export interface SetRenderingSegmentEffectStageRequest {
  segmentKey: string;
  stageIndex: number;
  effectStage: ConfiguredRenderEffectStage;
}

export type SetRenderingSegmentEffectStageResponse = MutationEnvelope;

export interface RemoveRenderingSegmentEffectStageRequest {
  segmentKey: string;
  stageIndex: number;
}

export type RemoveRenderingSegmentEffectStageResponse = MutationEnvelope;

export interface ReplaceRenderingSegmentEffectStagesRequest {
  segmentKey: string;
  effectStages: Array<ConfiguredRenderEffectStage>;
}

export type ReplaceRenderingSegmentEffectStagesResponse = MutationEnvelope;

export type GetPaletteCatalogRequest = undefined;

export type GetPaletteCatalogResponse = PaletteCatalogResponse;

export type GetRenderingOutputsRequest = undefined;

export type GetRenderingOutputsResponse = OutputsResponse;

export type AddRenderingOutputRequest = OutputDefinitionRequest;

export type AddRenderingOutputResponse = MutationEnvelope;

export interface GetRenderingOutputRequest {
  outputKey: string;
}

export type GetRenderingOutputResponse = OutputResponse;

export interface RemoveRenderingOutputRequest {
  outputKey: string;
}

export type RemoveRenderingOutputResponse = MutationEnvelope;

export interface GetRenderingSegmentStateRequest {
  segmentKey: string;
}

export type GetRenderingSegmentStateResponse = SegmentStateResponse;

export interface UpsertRenderingSegmentStateRequest {
  segmentKey: string;
}

export type UpsertRenderingSegmentStateResponse = MutationEnvelope;

export interface RemoveRenderingSegmentStateRequest {
  segmentKey: string;
}

export type RemoveRenderingSegmentStateResponse = MutationEnvelope;

export type GetEffectCatalogRequest = undefined;

export type GetEffectCatalogResponse = EffectCatalogResponse;

export interface SetRenderingSegmentRenderModeRequest {
  segmentKey: string;
  renderMode: ('off'|'effect'|'external');
}

export type SetRenderingSegmentRenderModeResponse = MutationEnvelope;

export type GetRenderingOutputCapabilitiesRequest = undefined;

export type GetRenderingOutputCapabilitiesResponse = OutputCapabilitiesResponse;

export interface GetRenderingSegmentDefinitionRequest {
  segmentKey: string;
}

export type GetRenderingSegmentDefinitionResponse = SegmentDefinitionResponse;

export interface RemoveRenderingSegmentDefinitionRequest {
  segmentKey: string;
}

export type RemoveRenderingSegmentDefinitionResponse = MutationEnvelope;

export interface GetPresetValueRequest {
  presetKey: string;
}

export type GetPresetValueResponse = PresetValueResponse;

export type SetPresetValueRequest = PresetMutationRequest;

export type SetPresetValueResponse = PresetMutationResponse;

export interface RemovePresetValueRequest {
  key: string;
}

export type RemovePresetValueResponse = PresetMutationResponse;

export interface SetRenderingSegmentPaletteRequest {
  segmentKey: string;
  paletteSource: string;
  paletteParameters: Array<NamedValue>;
}

export type SetRenderingSegmentPaletteResponse = MutationEnvelope;

export type GetRenderingSegmentStatesRequest = undefined;

export type GetRenderingSegmentStatesResponse = SegmentStatesResponse;

export type GetRenderingSegmentsOverviewRequest = undefined;

export type GetRenderingSegmentsOverviewResponse = SegmentsOverviewResponse;

export type SetSystemGlobalLightPowerRequest = GlobalLightPowerRequest;

export type SetSystemGlobalLightPowerResponse = GlobalLightSnapshot;

export type AddRenderingSegmentDefinitionRequest = SegmentDefinitionRequest;

export type AddRenderingSegmentDefinitionResponse = MutationEnvelope;

export interface SetRenderingSegmentEnabledRequest {
  segmentKey: string;
  enabled: boolean;
}

export type SetRenderingSegmentEnabledResponse = MutationEnvelope;

export type GetSystemGlobalLightRequest = undefined;

export type GetSystemGlobalLightResponse = GlobalLightSnapshot;

export interface SetRenderingSegmentDisplayRequest {
  segmentKey: string;
  colors: string;
}

export type SetRenderingSegmentDisplayResponse = MutationEnvelope;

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

  async getSystemRuntimeStatus()
  {
    return this._invokeOperation<GetSystemRuntimeStatusResponse>(operationCatalog.getSystemRuntimeStatus);
  }

  async getSystemHardware()
  {
    return this._invokeOperation<GetSystemHardwareResponse>(operationCatalog.getSystemHardware);
  }

  async setSystemGlobalBrightness(payload: SetSystemGlobalBrightnessRequest)
  {
    return this._invokeOperation<SetSystemGlobalBrightnessResponse, SetSystemGlobalBrightnessRequest>(operationCatalog.setSystemGlobalBrightness, payload);
  }

  async requestSystemReboot()
  {
    return this._invokeOperation<RequestSystemRebootResponse>(operationCatalog.requestSystemReboot);
  }

  async requestSystemRuntimeShutdown()
  {
    return this._invokeOperation<RequestSystemRuntimeShutdownResponse>(operationCatalog.requestSystemRuntimeShutdown);
  }

  async getPresetKeys(payload: GetPresetKeysRequest | undefined = undefined)
  {
    return this._invokeOperation<GetPresetKeysResponse, GetPresetKeysRequest>(operationCatalog.getPresetKeys, payload);
  }

  async discardRenderingDraft()
  {
    return this._invokeOperation<DiscardRenderingDraftResponse>(operationCatalog.discardRenderingDraft);
  }

  async applyRenderingDraft()
  {
    return this._invokeOperation<ApplyRenderingDraftResponse>(operationCatalog.applyRenderingDraft);
  }

  async setRenderingSegmentEffectStage(payload: SetRenderingSegmentEffectStageRequest)
  {
    return this._invokeOperation<SetRenderingSegmentEffectStageResponse, SetRenderingSegmentEffectStageRequest>(operationCatalog.setRenderingSegmentEffectStage, payload);
  }

  async removeRenderingSegmentEffectStage(payload: RemoveRenderingSegmentEffectStageRequest)
  {
    return this._invokeOperation<RemoveRenderingSegmentEffectStageResponse, RemoveRenderingSegmentEffectStageRequest>(operationCatalog.removeRenderingSegmentEffectStage, payload);
  }

  async replaceRenderingSegmentEffectStages(payload: ReplaceRenderingSegmentEffectStagesRequest)
  {
    return this._invokeOperation<ReplaceRenderingSegmentEffectStagesResponse, ReplaceRenderingSegmentEffectStagesRequest>(operationCatalog.replaceRenderingSegmentEffectStages, payload);
  }

  async getPaletteCatalog()
  {
    return this._invokeOperation<GetPaletteCatalogResponse>(operationCatalog.getPaletteCatalog);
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

  async getRenderingSegmentState(payload: GetRenderingSegmentStateRequest)
  {
    return this._invokeOperation<GetRenderingSegmentStateResponse, GetRenderingSegmentStateRequest>(operationCatalog.getRenderingSegmentState, payload);
  }

  async upsertRenderingSegmentState(payload: UpsertRenderingSegmentStateRequest)
  {
    return this._invokeOperation<UpsertRenderingSegmentStateResponse, UpsertRenderingSegmentStateRequest>(operationCatalog.upsertRenderingSegmentState, payload);
  }

  async removeRenderingSegmentState(payload: RemoveRenderingSegmentStateRequest)
  {
    return this._invokeOperation<RemoveRenderingSegmentStateResponse, RemoveRenderingSegmentStateRequest>(operationCatalog.removeRenderingSegmentState, payload);
  }

  async getEffectCatalog()
  {
    return this._invokeOperation<GetEffectCatalogResponse>(operationCatalog.getEffectCatalog);
  }

  async setRenderingSegmentRenderMode(payload: SetRenderingSegmentRenderModeRequest)
  {
    return this._invokeOperation<SetRenderingSegmentRenderModeResponse, SetRenderingSegmentRenderModeRequest>(operationCatalog.setRenderingSegmentRenderMode, payload);
  }

  async getRenderingOutputCapabilities()
  {
    return this._invokeOperation<GetRenderingOutputCapabilitiesResponse>(operationCatalog.getRenderingOutputCapabilities);
  }

  async getRenderingSegmentDefinition(payload: GetRenderingSegmentDefinitionRequest)
  {
    return this._invokeOperation<GetRenderingSegmentDefinitionResponse, GetRenderingSegmentDefinitionRequest>(operationCatalog.getRenderingSegmentDefinition, payload);
  }

  async removeRenderingSegmentDefinition(payload: RemoveRenderingSegmentDefinitionRequest)
  {
    return this._invokeOperation<RemoveRenderingSegmentDefinitionResponse, RemoveRenderingSegmentDefinitionRequest>(operationCatalog.removeRenderingSegmentDefinition, payload);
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

  async setRenderingSegmentPalette(payload: SetRenderingSegmentPaletteRequest)
  {
    return this._invokeOperation<SetRenderingSegmentPaletteResponse, SetRenderingSegmentPaletteRequest>(operationCatalog.setRenderingSegmentPalette, payload);
  }

  async getRenderingSegmentStates()
  {
    return this._invokeOperation<GetRenderingSegmentStatesResponse>(operationCatalog.getRenderingSegmentStates);
  }

  async getRenderingSegmentsOverview()
  {
    return this._invokeOperation<GetRenderingSegmentsOverviewResponse>(operationCatalog.getRenderingSegmentsOverview);
  }

  async setSystemGlobalLightPower(payload: SetSystemGlobalLightPowerRequest)
  {
    return this._invokeOperation<SetSystemGlobalLightPowerResponse, SetSystemGlobalLightPowerRequest>(operationCatalog.setSystemGlobalLightPower, payload);
  }

  async addRenderingSegmentDefinition(payload: AddRenderingSegmentDefinitionRequest)
  {
    return this._invokeOperation<AddRenderingSegmentDefinitionResponse, AddRenderingSegmentDefinitionRequest>(operationCatalog.addRenderingSegmentDefinition, payload);
  }

  async setRenderingSegmentEnabled(payload: SetRenderingSegmentEnabledRequest)
  {
    return this._invokeOperation<SetRenderingSegmentEnabledResponse, SetRenderingSegmentEnabledRequest>(operationCatalog.setRenderingSegmentEnabled, payload);
  }

  async getSystemGlobalLight()
  {
    return this._invokeOperation<GetSystemGlobalLightResponse>(operationCatalog.getSystemGlobalLight);
  }

  async setRenderingSegmentDisplay(payload: SetRenderingSegmentDisplayRequest)
  {
    return this._invokeOperation<SetRenderingSegmentDisplayResponse, SetRenderingSegmentDisplayRequest>(operationCatalog.setRenderingSegmentDisplay, payload);
  }
}

export async function createGeneratedApi(options: GeneratedApiClientOptions = {})
{
  return new GeneratedApiClient(options);
}

export default { GeneratedApiClient, createGeneratedApi, operationCatalog };
