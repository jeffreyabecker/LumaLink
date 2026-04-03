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
    "proxyPath": "system.runtime.status.get",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/runtime",
    "parameters": [],
    "hasBody": false
  },
  "requestSystemRuntimeShutdown": {
    "operationId": "requestSystemRuntimeShutdown",
    "proxyPath": "system.runtime.shutdown",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/system/runtime/shutdown",
    "parameters": [],
    "hasBody": false
  },
  "requestSystemReboot": {
    "operationId": "requestSystemReboot",
    "proxyPath": "system.reboot",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/system/reboot",
    "parameters": [],
    "hasBody": false
  },
  "getSystemGlobalLight": {
    "operationId": "getSystemGlobalLight",
    "proxyPath": "system.globalLight.get",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/global-light",
    "parameters": [],
    "hasBody": false
  },
  "setSystemGlobalLightPower": {
    "operationId": "setSystemGlobalLightPower",
    "proxyPath": "system.globalLightState.set",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/system/global-light/power",
    "parameters": [],
    "hasBody": true
  },
  "setSystemGlobalBrightness": {
    "operationId": "setSystemGlobalBrightness",
    "proxyPath": "system.globalBrightness.set",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/system/global-light/brightness",
    "parameters": [],
    "hasBody": true
  },
  "getSystemHardware": {
    "operationId": "getSystemHardware",
    "proxyPath": "system.hardware.get",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/system/hardware",
    "parameters": [],
    "hasBody": false
  },
  "getEffectCatalog": {
    "operationId": "getEffectCatalog",
    "proxyPath": "effects.catalog.get",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/effects",
    "parameters": [],
    "hasBody": false
  },
  "getPaletteCatalog": {
    "operationId": "getPaletteCatalog",
    "proxyPath": "palettes.catalog.get",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/palettes",
    "parameters": [],
    "hasBody": false
  },
  "getPresetKeys": {
    "operationId": "getPresetKeys",
    "proxyPath": "presets.keys.get",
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
  "getPresetValue": {
    "operationId": "getPresetValue",
    "proxyPath": "presets.value.get",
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
    "proxyPath": "presets.value.set",
    "bindingKind": "rest.PUT",
    "addressTemplate": "/api/presets/value",
    "parameters": [],
    "hasBody": true
  },
  "removePresetValue": {
    "operationId": "removePresetValue",
    "proxyPath": "presets.value.remove",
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
  "getRenderingOutputCapabilities": {
    "operationId": "getRenderingOutputCapabilities",
    "proxyPath": "rendering.outputCapabilities.get",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/output-capabilities",
    "parameters": [],
    "hasBody": false
  },
  "getRenderingOutputs": {
    "operationId": "getRenderingOutputs",
    "proxyPath": "rendering.outputs.get",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/outputs",
    "parameters": [],
    "hasBody": false
  },
  "addRenderingOutput": {
    "operationId": "addRenderingOutput",
    "proxyPath": "rendering.output.add",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/outputs",
    "parameters": [],
    "hasBody": true
  },
  "getRenderingOutput": {
    "operationId": "getRenderingOutput",
    "proxyPath": "rendering.output.get",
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
    "proxyPath": "rendering.output.remove",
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
  "addRenderingSegmentDefinition": {
    "operationId": "addRenderingSegmentDefinition",
    "proxyPath": "rendering.segmentDefinition.add",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/segment-definitions",
    "parameters": [],
    "hasBody": true
  },
  "getRenderingSegmentDefinition": {
    "operationId": "getRenderingSegmentDefinition",
    "proxyPath": "rendering.segmentDefinition.get",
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
    "proxyPath": "rendering.segmentDefinition.remove",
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
  "getRenderingSegmentStates": {
    "operationId": "getRenderingSegmentStates",
    "proxyPath": "rendering.segmentStates.get",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segment-states",
    "parameters": [],
    "hasBody": false
  },
  "getRenderingSegmentsOverview": {
    "operationId": "getRenderingSegmentsOverview",
    "proxyPath": "rendering.segments.overview.get",
    "bindingKind": "rest.GET",
    "addressTemplate": "/api/rendering/segments/overview",
    "parameters": [],
    "hasBody": false
  },
  "getRenderingSegmentState": {
    "operationId": "getRenderingSegmentState",
    "proxyPath": "rendering.segmentState.get",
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
    "proxyPath": "rendering.segmentState.upsert",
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
    "proxyPath": "rendering.segmentState.remove",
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
  "setRenderingSegmentRenderMode": {
    "operationId": "setRenderingSegmentRenderMode",
    "proxyPath": "rendering.segmentState.renderMode.set",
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
  "setRenderingSegmentEnabled": {
    "operationId": "setRenderingSegmentEnabled",
    "proxyPath": "rendering.segmentState.enabled.set",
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
  "setRenderingSegmentPalette": {
    "operationId": "setRenderingSegmentPalette",
    "proxyPath": "rendering.segmentState.palette.set",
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
  "replaceRenderingSegmentEffectStages": {
    "operationId": "replaceRenderingSegmentEffectStages",
    "proxyPath": "rendering.segmentState.effectStages.set",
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
  "setRenderingSegmentEffectStage": {
    "operationId": "setRenderingSegmentEffectStage",
    "proxyPath": "rendering.segmentState.effectStage.set",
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
    "proxyPath": "rendering.segmentState.effectStage.remove",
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
  "setRenderingSegmentDisplay": {
    "operationId": "setRenderingSegmentDisplay",
    "proxyPath": "rendering.segmentState.display.set",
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
  },
  "applyRenderingDraft": {
    "operationId": "applyRenderingDraft",
    "proxyPath": "rendering.apply",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/draft/apply",
    "parameters": [],
    "hasBody": false
  },
  "discardRenderingDraft": {
    "operationId": "discardRenderingDraft",
    "proxyPath": "rendering.discard",
    "bindingKind": "rest.POST",
    "addressTemplate": "/api/rendering/draft/discard",
    "parameters": [],
    "hasBody": false
  }
};

export function createApi()
{
  return createApiFromManifest(catalogApiManifest);
}
