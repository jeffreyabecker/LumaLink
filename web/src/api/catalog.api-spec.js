/* eslint-disable */
// AUTO-GENERATED FILE. DO NOT EDIT MANUALLY.
// Source: emitted OpenAPI document
import { createApiFromManifest } from './catalog-runtime.js';

const catalogApiManifest = {
  "getOpenApiDocument": {
    "operationId": "getOpenApiDocument",
    "proxyPath": "getOpenApiDocument",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/openapi.json",
    "parameters": [],
    "hasBody": false
  },
  "getSystemRuntimeStatus": {
    "operationId": "getSystemRuntimeStatus",
    "proxyPath": "getSystemRuntimeStatus",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/runtime",
    "parameters": [],
    "hasBody": false
  },
  "getSystemHardware": {
    "operationId": "getSystemHardware",
    "proxyPath": "getSystemHardware",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/hardware",
    "parameters": [],
    "hasBody": false
  },
  "setSystemGlobalBrightness": {
    "operationId": "setSystemGlobalBrightness",
    "proxyPath": "setSystemGlobalBrightness",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/system/global-light/brightness",
    "parameters": [],
    "hasBody": true
  },
  "requestSystemReboot": {
    "operationId": "requestSystemReboot",
    "proxyPath": "requestSystemReboot",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/system/reboot",
    "parameters": [],
    "hasBody": false
  },
  "requestSystemRuntimeShutdown": {
    "operationId": "requestSystemRuntimeShutdown",
    "proxyPath": "requestSystemRuntimeShutdown",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/system/runtime/shutdown",
    "parameters": [],
    "hasBody": false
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
    "hasBody": false
  },
  "getPaletteCatalog": {
    "operationId": "getPaletteCatalog",
    "proxyPath": "getPaletteCatalog",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes",
    "parameters": [],
    "hasBody": false
  },
  "discardRenderingDraft": {
    "operationId": "discardRenderingDraft",
    "proxyPath": "discardRenderingDraft",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/draft/discard",
    "parameters": [],
    "hasBody": false
  },
  "applyRenderingDraft": {
    "operationId": "applyRenderingDraft",
    "proxyPath": "applyRenderingDraft",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/draft/apply",
    "parameters": [],
    "hasBody": false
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
    "hasBody": true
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
    "hasBody": false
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
    "hasBody": true
  },
  "getRenderingOutputs": {
    "operationId": "getRenderingOutputs",
    "proxyPath": "getRenderingOutputs",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/outputs",
    "parameters": [],
    "hasBody": false
  },
  "addRenderingOutput": {
    "operationId": "addRenderingOutput",
    "proxyPath": "addRenderingOutput",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/outputs",
    "parameters": [],
    "hasBody": true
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
    "hasBody": false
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
    "hasBody": false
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
    "hasBody": false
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
    "hasBody": false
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
    "hasBody": false
  },
  "getEffectCatalog": {
    "operationId": "getEffectCatalog",
    "proxyPath": "getEffectCatalog",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/effects",
    "parameters": [],
    "hasBody": false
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
    "hasBody": true
  },
  "getRenderingOutputCapabilities": {
    "operationId": "getRenderingOutputCapabilities",
    "proxyPath": "getRenderingOutputCapabilities",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/output-capabilities",
    "parameters": [],
    "hasBody": false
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
    "hasBody": false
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
    "hasBody": false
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
    "hasBody": false
  },
  "setPresetValue": {
    "operationId": "setPresetValue",
    "proxyPath": "setPresetValue",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/presets/value",
    "parameters": [],
    "hasBody": true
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
    "hasBody": false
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
    "hasBody": true
  },
  "getRenderingSegmentStates": {
    "operationId": "getRenderingSegmentStates",
    "proxyPath": "getRenderingSegmentStates",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segment-states",
    "parameters": [],
    "hasBody": false
  },
  "getRenderingSegmentsOverview": {
    "operationId": "getRenderingSegmentsOverview",
    "proxyPath": "getRenderingSegmentsOverview",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segments/overview",
    "parameters": [],
    "hasBody": false
  },
  "setSystemGlobalLightPower": {
    "operationId": "setSystemGlobalLightPower",
    "proxyPath": "setSystemGlobalLightPower",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/system/global-light/power",
    "parameters": [],
    "hasBody": true
  },
  "addRenderingSegmentDefinition": {
    "operationId": "addRenderingSegmentDefinition",
    "proxyPath": "addRenderingSegmentDefinition",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/segment-definitions",
    "parameters": [],
    "hasBody": true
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
    "hasBody": true
  },
  "getSystemGlobalLight": {
    "operationId": "getSystemGlobalLight",
    "proxyPath": "getSystemGlobalLight",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/global-light",
    "parameters": [],
    "hasBody": false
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
    "hasBody": true
  }
};

export function createApi()
{
  return createApiFromManifest(catalogApiManifest);
}
