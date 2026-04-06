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
  "getSystemGlobalLight": {
    "operationId": "getSystemGlobalLight",
    "proxyPath": "getSystemGlobalLight",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/global-light",
    "parameters": [],
    "bodyFields": []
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
  "applySceneDefinition": {
    "operationId": "applySceneDefinition",
    "proxyPath": "applySceneDefinition",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/scenes/apply",
    "parameters": [],
    "bodyFields": [
      "sceneId",
      "segmentKeys",
      "abstractParameters"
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
  "getRenderingSegmentsOverview": {
    "operationId": "getRenderingSegmentsOverview",
    "proxyPath": "getRenderingSegmentsOverview",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segments/overview",
    "parameters": [],
    "bodyFields": []
  },
  "getRenderingSegmentStates": {
    "operationId": "getRenderingSegmentStates",
    "proxyPath": "getRenderingSegmentStates",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segment-states",
    "parameters": [],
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
  "getRenderingOutputCapabilities": {
    "operationId": "getRenderingOutputCapabilities",
    "proxyPath": "getRenderingOutputCapabilities",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/output-capabilities",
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
  "getEffectCatalog": {
    "operationId": "getEffectCatalog",
    "proxyPath": "getEffectCatalog",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/effects",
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
  "getHomepagePaletteCuration": {
    "operationId": "getHomepagePaletteCuration",
    "proxyPath": "getHomepagePaletteCuration",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes/curation/homepage",
    "parameters": [],
    "bodyFields": []
  },
  "setHomepagePaletteCuration": {
    "operationId": "setHomepagePaletteCuration",
    "proxyPath": "setHomepagePaletteCuration",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/palettes/curation/homepage",
    "parameters": [],
    "bodyFields": [
      "paletteIds"
    ]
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
  "getSceneDefinition": {
    "operationId": "getSceneDefinition",
    "proxyPath": "getSceneDefinition",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/scenes/library/item",
    "parameters": [
      {
        "sourceKind": "query",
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
    "addressTemplate": "/api/scenes/library/item",
    "parameters": [],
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
    "addressTemplate": "/api/scenes/library/item",
    "parameters": [
      {
        "sourceKind": "query",
        "sourceName": "sceneId",
        "payloadField": "sceneId"
      }
    ],
    "bodyFields": []
  },
  "listSceneBuiltInLookups": {
    "operationId": "listSceneBuiltInLookups",
    "proxyPath": "listSceneBuiltInLookups",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/scenes/lookups",
    "parameters": [],
    "bodyFields": []
  },
  "listStoppedPalettes": {
    "operationId": "listStoppedPalettes",
    "proxyPath": "listStoppedPalettes",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes/library",
    "parameters": [],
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
  "getStoppedPalette": {
    "operationId": "getStoppedPalette",
    "proxyPath": "getStoppedPalette",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes/library/item",
    "parameters": [
      {
        "sourceKind": "query",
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
    "addressTemplate": "/api/palettes/library/item",
    "parameters": [],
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
    "addressTemplate": "/api/palettes/library/item",
    "parameters": [
      {
        "sourceKind": "query",
        "sourceName": "paletteId",
        "payloadField": "paletteId"
      }
    ],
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
  "discardRenderingDraft": {
    "operationId": "discardRenderingDraft",
    "proxyPath": "discardRenderingDraft",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/draft/discard",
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
  "getPaletteCatalog": {
    "operationId": "getPaletteCatalog",
    "proxyPath": "getPaletteCatalog",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes",
    "parameters": [],
    "bodyFields": []
  },
  "listScenes": {
    "operationId": "listScenes",
    "proxyPath": "listScenes",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/scenes/library",
    "parameters": [],
    "bodyFields": []
  },
  "getHomepageSceneIds": {
    "operationId": "getHomepageSceneIds",
    "proxyPath": "getHomepageSceneIds",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/scenes/curation/homepage",
    "parameters": [],
    "bodyFields": []
  },
  "setHomepageSceneIds": {
    "operationId": "setHomepageSceneIds",
    "proxyPath": "setHomepageSceneIds",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/scenes/curation/homepage",
    "parameters": [],
    "bodyFields": [
      "sceneIds"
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

export interface StoppedPaletteRecord {
  id: string;
  displayName: string;
  stops: string;
}

export interface StoppedPaletteListResponse {
  schemaVersion: number;
  stateVersion: number;
  palettes: Array<StoppedPaletteRecord>;
}

export interface StoppedPaletteItemResponse {
  schemaVersion: number;
  stateVersion: number;
  palette: StoppedPaletteRecord;
}

export interface StoppedPaletteMutationRequest {
  id: string;
  displayName: string;
  stops: string;
}

export interface StoppedPaletteMutationResponse {
  schemaVersion: number;
  stateVersion: number;
  paletteId: string;
}

export interface HomepagePaletteCurationRequest {
  paletteIds: Array<string>;
}

export interface HomepagePaletteCurationResponse {
  schemaVersion: number;
  stateVersion: number;
  paletteIds: Array<string>;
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

export type SceneLookupChoiceValue = (string|number|number);

export interface SceneLookupChoice {
  displayName: string;
  value: SceneLookupChoiceValue;
}

export interface SceneBuiltInLookupDefinition {
  builtInType: string;
  choices: Array<SceneLookupChoice>;
}

export interface SceneAbstractParameterDescriptor {
  id: string;
  displayName: string;
  type: ('Slider'|'Toggle'|'Select'|'Lookup');
  minValue?: number;
  maxValue?: number;
  defaultValue?: number;
  choices?: Array<SceneLookupChoice>;
  defaultChoice?: number;
  builtInType?: string;
  unit?: string;
  icon?: string;
}

export interface SceneExpressionValue {
  expr: string;
}

export interface SceneReferenceValue {
  ref: string;
}

export type SceneStageParameterValue = (ScalarValue|SceneExpressionValue|SceneReferenceValue);

export type SceneStageParameters = Record<string, SceneStageParameterValue>;

export interface SceneStageRecord {
  stageIndex: number;
  effectId: string;
  parameters: SceneStageParameters;
}

export interface SceneDefinitionRecord {
  schemaVersion: number;
  kind: 'scene-definition';
  id: string;
  displayName: string;
  description: string;
  tags: Array<string>;
  version: number;
  abstractParameters: Array<SceneAbstractParameterDescriptor>;
  stages: Array<SceneStageRecord>;
}

export interface SceneLibraryListResponse {
  schemaVersion: number;
  stateVersion: number;
  scenes: Array<SceneDefinitionRecord>;
}

export interface SceneLibraryItemResponse {
  schemaVersion: number;
  stateVersion: number;
  scene: SceneDefinitionRecord;
}

export interface SceneMutationResponse {
  schemaVersion: number;
  stateVersion: number;
  sceneId: string;
}

export interface SceneApplyRequest {
  sceneId: string;
  segmentKeys: Array<string>;
  abstractParameters?: Array<NamedValue>;
}

export interface SceneBuiltInLookupListResponse {
  schemaVersion: number;
  stateVersion: number;
  builtInLookups: Array<SceneBuiltInLookupDefinition>;
}

export interface HomepageSceneCurationRequest {
  sceneIds: Array<string>;
}

export interface HomepageSceneCurationResponse {
  schemaVersion: number;
  stateVersion: number;
  sceneIds: Array<string>;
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

export type GetSystemGlobalLightRequest = undefined;

export type GetSystemGlobalLightResponse = GlobalLightSnapshot;

export type RequestSystemRebootRequest = undefined;

export type RequestSystemRebootResponse = AcceptedEnvelope;

export type RequestSystemRuntimeShutdownRequest = undefined;

export type RequestSystemRuntimeShutdownResponse = AcceptedEnvelope;

export type ApplySceneDefinitionRequest = SceneApplyRequest;

export type ApplySceneDefinitionResponse = MutationEnvelope;

export type AddRenderingSegmentDefinitionRequest = SegmentDefinitionRequest;

export type AddRenderingSegmentDefinitionResponse = MutationEnvelope;

export type GetRenderingSegmentsOverviewRequest = undefined;

export type GetRenderingSegmentsOverviewResponse = SegmentsOverviewResponse;

export type GetRenderingSegmentStatesRequest = undefined;

export type GetRenderingSegmentStatesResponse = SegmentStatesResponse;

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

export type GetRenderingOutputCapabilitiesRequest = undefined;

export type GetRenderingOutputCapabilitiesResponse = OutputCapabilitiesResponse;

export interface SetRenderingSegmentRenderModeRequest {
  segmentKey: string;
  renderMode: ('off'|'effect'|'external');
}

export type SetRenderingSegmentRenderModeResponse = MutationEnvelope;

export type SetSystemGlobalLightPowerRequest = GlobalLightPowerRequest;

export type SetSystemGlobalLightPowerResponse = GlobalLightSnapshot;

export type GetEffectCatalogRequest = undefined;

export type GetEffectCatalogResponse = EffectCatalogResponse;

export interface GetRenderingSegmentDefinitionRequest {
  segmentKey: string;
}

export type GetRenderingSegmentDefinitionResponse = SegmentDefinitionResponse;

export interface RemoveRenderingSegmentDefinitionRequest {
  segmentKey: string;
}

export type RemoveRenderingSegmentDefinitionResponse = MutationEnvelope;

export type GetHomepagePaletteCurationRequest = undefined;

export type GetHomepagePaletteCurationResponse = HomepagePaletteCurationResponse;

export type SetHomepagePaletteCurationRequest = HomepagePaletteCurationRequest;

export type SetHomepagePaletteCurationResponse = HomepagePaletteCurationResponse;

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

export interface GetRenderingOutputRequest {
  outputKey: string;
}

export type GetRenderingOutputResponse = OutputResponse;

export interface RemoveRenderingOutputRequest {
  outputKey: string;
}

export type RemoveRenderingOutputResponse = MutationEnvelope;

export type GetRenderingOutputsRequest = undefined;

export type GetRenderingOutputsResponse = OutputsResponse;

export type AddRenderingOutputRequest = OutputDefinitionRequest;

export type AddRenderingOutputResponse = MutationEnvelope;

export interface GetSceneDefinitionRequest {
  sceneId: string;
}

export type GetSceneDefinitionResponse = SceneLibraryItemResponse;

export type UpsertSceneDefinitionRequest = SceneDefinitionRecord;

export type UpsertSceneDefinitionResponse = SceneMutationResponse;

export interface RemoveSceneDefinitionRequest {
  sceneId: string;
}

export type RemoveSceneDefinitionResponse = SceneMutationResponse;

export type ListSceneBuiltInLookupsRequest = undefined;

export type ListSceneBuiltInLookupsResponse = SceneBuiltInLookupListResponse;

export type ListStoppedPalettesRequest = undefined;

export type ListStoppedPalettesResponse = StoppedPaletteListResponse;

export interface ReplaceRenderingSegmentEffectStagesRequest {
  segmentKey: string;
  effectStages: Array<ConfiguredRenderEffectStage>;
}

export type ReplaceRenderingSegmentEffectStagesResponse = MutationEnvelope;

export interface SetRenderingSegmentPaletteRequest {
  segmentKey: string;
  paletteSource: string;
  paletteParameters: Array<NamedValue>;
}

export type SetRenderingSegmentPaletteResponse = MutationEnvelope;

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

export interface GetStoppedPaletteRequest {
  paletteId: string;
}

export type GetStoppedPaletteResponse = StoppedPaletteItemResponse;

export type UpsertStoppedPaletteRequest = StoppedPaletteMutationRequest;

export type UpsertStoppedPaletteResponse = StoppedPaletteMutationResponse;

export interface RemoveStoppedPaletteRequest {
  paletteId: string;
}

export type RemoveStoppedPaletteResponse = StoppedPaletteMutationResponse;

export type ApplyRenderingDraftRequest = undefined;

export type ApplyRenderingDraftResponse = MutationEnvelope;

export interface SetRenderingSegmentEnabledRequest {
  segmentKey: string;
  enabled: boolean;
}

export type SetRenderingSegmentEnabledResponse = MutationEnvelope;

export type DiscardRenderingDraftRequest = undefined;

export type DiscardRenderingDraftResponse = MutationEnvelope;

export interface SetRenderingSegmentDisplayRequest {
  segmentKey: string;
  colors: string;
}

export type SetRenderingSegmentDisplayResponse = MutationEnvelope;

export interface GetPresetKeysRequest {
  startsWith?: string;
}

export type GetPresetKeysResponse = PresetKeysResponse;

export type GetPaletteCatalogRequest = undefined;

export type GetPaletteCatalogResponse = PaletteCatalogResponse;

export type ListScenesRequest = undefined;

export type ListScenesResponse = SceneLibraryListResponse;

export type GetHomepageSceneIdsRequest = undefined;

export type GetHomepageSceneIdsResponse = HomepageSceneCurationResponse;

export type SetHomepageSceneIdsRequest = HomepageSceneCurationRequest;

export type SetHomepageSceneIdsResponse = HomepageSceneCurationResponse;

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

  async getSystemGlobalLight()
  {
    return this._invokeOperation<GetSystemGlobalLightResponse>(operationCatalog.getSystemGlobalLight);
  }

  async requestSystemReboot()
  {
    return this._invokeOperation<RequestSystemRebootResponse>(operationCatalog.requestSystemReboot);
  }

  async requestSystemRuntimeShutdown()
  {
    return this._invokeOperation<RequestSystemRuntimeShutdownResponse>(operationCatalog.requestSystemRuntimeShutdown);
  }

  async applySceneDefinition(payload: ApplySceneDefinitionRequest)
  {
    return this._invokeOperation<ApplySceneDefinitionResponse, ApplySceneDefinitionRequest>(operationCatalog.applySceneDefinition, payload);
  }

  async addRenderingSegmentDefinition(payload: AddRenderingSegmentDefinitionRequest)
  {
    return this._invokeOperation<AddRenderingSegmentDefinitionResponse, AddRenderingSegmentDefinitionRequest>(operationCatalog.addRenderingSegmentDefinition, payload);
  }

  async getRenderingSegmentsOverview()
  {
    return this._invokeOperation<GetRenderingSegmentsOverviewResponse>(operationCatalog.getRenderingSegmentsOverview);
  }

  async getRenderingSegmentStates()
  {
    return this._invokeOperation<GetRenderingSegmentStatesResponse>(operationCatalog.getRenderingSegmentStates);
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

  async getRenderingOutputCapabilities()
  {
    return this._invokeOperation<GetRenderingOutputCapabilitiesResponse>(operationCatalog.getRenderingOutputCapabilities);
  }

  async setRenderingSegmentRenderMode(payload: SetRenderingSegmentRenderModeRequest)
  {
    return this._invokeOperation<SetRenderingSegmentRenderModeResponse, SetRenderingSegmentRenderModeRequest>(operationCatalog.setRenderingSegmentRenderMode, payload);
  }

  async setSystemGlobalLightPower(payload: SetSystemGlobalLightPowerRequest)
  {
    return this._invokeOperation<SetSystemGlobalLightPowerResponse, SetSystemGlobalLightPowerRequest>(operationCatalog.setSystemGlobalLightPower, payload);
  }

  async getEffectCatalog()
  {
    return this._invokeOperation<GetEffectCatalogResponse>(operationCatalog.getEffectCatalog);
  }

  async getRenderingSegmentDefinition(payload: GetRenderingSegmentDefinitionRequest)
  {
    return this._invokeOperation<GetRenderingSegmentDefinitionResponse, GetRenderingSegmentDefinitionRequest>(operationCatalog.getRenderingSegmentDefinition, payload);
  }

  async removeRenderingSegmentDefinition(payload: RemoveRenderingSegmentDefinitionRequest)
  {
    return this._invokeOperation<RemoveRenderingSegmentDefinitionResponse, RemoveRenderingSegmentDefinitionRequest>(operationCatalog.removeRenderingSegmentDefinition, payload);
  }

  async getHomepagePaletteCuration()
  {
    return this._invokeOperation<GetHomepagePaletteCurationResponse>(operationCatalog.getHomepagePaletteCuration);
  }

  async setHomepagePaletteCuration(payload: SetHomepagePaletteCurationRequest)
  {
    return this._invokeOperation<SetHomepagePaletteCurationResponse, SetHomepagePaletteCurationRequest>(operationCatalog.setHomepagePaletteCuration, payload);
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

  async getRenderingOutput(payload: GetRenderingOutputRequest)
  {
    return this._invokeOperation<GetRenderingOutputResponse, GetRenderingOutputRequest>(operationCatalog.getRenderingOutput, payload);
  }

  async removeRenderingOutput(payload: RemoveRenderingOutputRequest)
  {
    return this._invokeOperation<RemoveRenderingOutputResponse, RemoveRenderingOutputRequest>(operationCatalog.removeRenderingOutput, payload);
  }

  async getRenderingOutputs()
  {
    return this._invokeOperation<GetRenderingOutputsResponse>(operationCatalog.getRenderingOutputs);
  }

  async addRenderingOutput(payload: AddRenderingOutputRequest)
  {
    return this._invokeOperation<AddRenderingOutputResponse, AddRenderingOutputRequest>(operationCatalog.addRenderingOutput, payload);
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

  async listSceneBuiltInLookups()
  {
    return this._invokeOperation<ListSceneBuiltInLookupsResponse>(operationCatalog.listSceneBuiltInLookups);
  }

  async listStoppedPalettes()
  {
    return this._invokeOperation<ListStoppedPalettesResponse>(operationCatalog.listStoppedPalettes);
  }

  async replaceRenderingSegmentEffectStages(payload: ReplaceRenderingSegmentEffectStagesRequest)
  {
    return this._invokeOperation<ReplaceRenderingSegmentEffectStagesResponse, ReplaceRenderingSegmentEffectStagesRequest>(operationCatalog.replaceRenderingSegmentEffectStages, payload);
  }

  async setRenderingSegmentPalette(payload: SetRenderingSegmentPaletteRequest)
  {
    return this._invokeOperation<SetRenderingSegmentPaletteResponse, SetRenderingSegmentPaletteRequest>(operationCatalog.setRenderingSegmentPalette, payload);
  }

  async setRenderingSegmentEffectStage(payload: SetRenderingSegmentEffectStageRequest)
  {
    return this._invokeOperation<SetRenderingSegmentEffectStageResponse, SetRenderingSegmentEffectStageRequest>(operationCatalog.setRenderingSegmentEffectStage, payload);
  }

  async removeRenderingSegmentEffectStage(payload: RemoveRenderingSegmentEffectStageRequest)
  {
    return this._invokeOperation<RemoveRenderingSegmentEffectStageResponse, RemoveRenderingSegmentEffectStageRequest>(operationCatalog.removeRenderingSegmentEffectStage, payload);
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

  async applyRenderingDraft()
  {
    return this._invokeOperation<ApplyRenderingDraftResponse>(operationCatalog.applyRenderingDraft);
  }

  async setRenderingSegmentEnabled(payload: SetRenderingSegmentEnabledRequest)
  {
    return this._invokeOperation<SetRenderingSegmentEnabledResponse, SetRenderingSegmentEnabledRequest>(operationCatalog.setRenderingSegmentEnabled, payload);
  }

  async discardRenderingDraft()
  {
    return this._invokeOperation<DiscardRenderingDraftResponse>(operationCatalog.discardRenderingDraft);
  }

  async setRenderingSegmentDisplay(payload: SetRenderingSegmentDisplayRequest)
  {
    return this._invokeOperation<SetRenderingSegmentDisplayResponse, SetRenderingSegmentDisplayRequest>(operationCatalog.setRenderingSegmentDisplay, payload);
  }

  async getPresetKeys(payload: GetPresetKeysRequest | undefined = undefined)
  {
    return this._invokeOperation<GetPresetKeysResponse, GetPresetKeysRequest>(operationCatalog.getPresetKeys, payload);
  }

  async getPaletteCatalog()
  {
    return this._invokeOperation<GetPaletteCatalogResponse>(operationCatalog.getPaletteCatalog);
  }

  async listScenes()
  {
    return this._invokeOperation<ListScenesResponse>(operationCatalog.listScenes);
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
