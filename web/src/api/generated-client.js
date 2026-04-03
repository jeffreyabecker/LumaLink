// AUTO-GENERATED API CLIENT. DO NOT EDIT.
// Generated from web/build-generated/http-openapi.json.

const operationCatalog = {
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
};

/**
 * @typedef {object} ProblemResponse
 * @property {string} code
 * @property {string} message
 */

/**
 * @typedef {object} AcceptedEnvelope
 * @property {number} schemaVersion
 * @property {'accepted'} outcome
 * @property {number} [stateVersion]
 * @property {number} [previousStateVersion]
 */

/**
 * @typedef {object} MutationEnvelope
 * @property {number} schemaVersion
 * @property {('created'|'updated'|'deleted'|'applied'|'discarded'|'noChange')} outcome
 * @property {number} stateVersion
 * @property {number} [previousStateVersion]
 */

/** @typedef {(string|number|number|boolean|Object<string, *>|Array<*>|null)} ScalarValue */

/**
 * @typedef {object} NamedValue
 * @property {string} id
 * @property {ScalarValue} value
 */

/** @typedef {Object<string, *>} OutputConfig */

/**
 * @typedef {object} OutputDefinition
 * @property {string} outputKey
 * @property {string} title
 * @property {string} type
 * @property {number} length
 * @property {OutputConfig} config
 */

/**
 * @typedef {object} OutputDefinitionRequest
 * @property {OutputDefinition} output
 */

/**
 * @typedef {object} OutputsResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<OutputDefinition>} outputs
 */

/**
 * @typedef {object} OutputResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {OutputDefinition} output
 */

/**
 * @typedef {object} SegmentRun
 * @property {string} outputKey
 * @property {number} pixelStart
 * @property {number} pixelLength
 */

/**
 * @typedef {object} SegmentDefinition
 * @property {string} segmentKey
 * @property {string} title
 * @property {Array<SegmentRun>} runs
 */

/**
 * @typedef {object} SegmentDefinitionRequest
 * @property {SegmentDefinition} segment
 */

/**
 * @typedef {object} SegmentDefinitionResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {SegmentDefinition} segment
 */

/**
 * @typedef {object} ConfiguredRenderEffectStage
 * @property {string} effectId
 * @property {boolean} enabled
 * @property {Array<NamedValue>} parameters
 */

/**
 * @typedef {object} SegmentState
 * @property {string} segmentKey
 * @property {boolean} enabled
 * @property {('off'|'effect'|'external')} renderMode
 * @property {string} paletteSource
 * @property {Array<NamedValue>} paletteParameters
 * @property {Array<ConfiguredRenderEffectStage>} effectStages
 */

/**
 * @typedef {object} SegmentStateResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {SegmentState} segment
 */

/**
 * @typedef {object} SegmentStatesResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<SegmentState>} segments
 */

/**
 * @typedef {object} SegmentsOverviewItem
 * @property {SegmentDefinition} segment
 * @property {boolean} active
 * @property {SegmentState} [activeState]
 */

/**
 * @typedef {object} SegmentsOverviewResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<SegmentsOverviewItem>} segments
 */

/**
 * @typedef {object} OutputCapability
 * @property {string} type
 * @property {string} description
 * @property {Object<string, *>} configSchema
 * @property {Array<string>} resourceHints
 */

/**
 * @typedef {object} OutputCapabilitiesResponse
 * @property {number} schemaVersion
 * @property {number} capabilityVersion
 * @property {Array<OutputCapability>} capabilities
 */

/**
 * @typedef {object} SegmentRenderModeRequest
 * @property {('off'|'effect'|'external')} renderMode
 */

/**
 * @typedef {object} SegmentEnabledRequest
 * @property {boolean} enabled
 */

/**
 * @typedef {object} SegmentPaletteRequest
 * @property {string} paletteSource
 * @property {Array<NamedValue>} paletteParameters
 */

/**
 * @typedef {object} SegmentDisplayRequest
 * @property {string} colors
 */

/**
 * @typedef {object} SegmentEffectStagesRequest
 * @property {Array<ConfiguredRenderEffectStage>} effectStages
 */

/**
 * @typedef {object} SegmentEffectStageRequest
 * @property {ConfiguredRenderEffectStage} effectStage
 */

/**
 * @typedef {object} EffectParameterOption
 * @property {string} id
 * @property {string} displayName
 */

/**
 * @typedef {object} EffectParameterDescriptor
 * @property {string} id
 * @property {string} displayName
 * @property {string} icon
 * @property {string} valueType
 * @property {string} controlType
 * @property {ScalarValue} initialValue
 * @property {ScalarValue} minValue
 * @property {ScalarValue} maxValue
 * @property {Array<EffectParameterOption>} options
 * @property {string} [unit]
 */

/**
 * @typedef {object} EffectCatalogEntry
 * @property {string} id
 * @property {string} displayName
 * @property {string} sourceModule
 * @property {string} description
 * @property {Array<string>} tags
 * @property {Array<EffectParameterDescriptor>} parameters
 */

/**
 * @typedef {object} EffectCatalogResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number} catalogVersion
 * @property {Array<EffectCatalogEntry>} effects
 */

/**
 * @typedef {object} PaletteCatalogEntry
 * @property {string} id
 * @property {string} displayName
 * @property {Array<EffectParameterDescriptor>} parameters
 */

/**
 * @typedef {object} PaletteCatalogResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<PaletteCatalogEntry>} palettes
 */

/**
 * @typedef {object} PresetKeysResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<string>} keys
 */

/**
 * @typedef {object} PresetValueResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {string} key
 * @property {boolean} found
 * @property {(string|null)} value
 */

/**
 * @typedef {object} PresetMutationRequest
 * @property {string} key
 * @property {ScalarValue} value
 */

/**
 * @typedef {object} PresetMutationResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {string} key
 */

/**
 * @typedef {object} RuntimeStatusResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {string} lifecycleState
 * @property {boolean} ready
 * @property {boolean} degraded
 * @property {number} millisecondsPerTick
 * @property {Array<string>} degradedReasons
 */

/**
 * @typedef {object} BrightnessRange
 * @property {number} min
 * @property {number} max
 */

/**
 * @typedef {object} GlobalLightSnapshot
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {('on'|'off')} power
 * @property {number} brightness
 * @property {BrightnessRange} brightnessRange
 */

/**
 * @typedef {object} GlobalLightPowerRequest
 * @property {('on'|'off')} state
 */

/**
 * @typedef {object} GlobalBrightnessRequest
 * @property {number} brightness
 */

/**
 * @typedef {object} HardwareResourcePool
 * @property {string} resourceType
 * @property {number} totalCount
 * @property {number} allocatedCount
 * @property {number} availableCount
 * @property {boolean} individuallyAddressable
 */

/**
 * @typedef {object} HardwareAllocation
 * @property {string} resourceType
 * @property {number} index
 * @property {string} owner
 * @property {string} ownerKey
 * @property {string} purpose
 */

/**
 * @typedef {object} HardwareSnapshotResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<HardwareResourcePool>} resourcePools
 * @property {Array<HardwareAllocation>} allocations
 */

/** @typedef {undefined} GetOpenApiDocumentRequest */

/** @typedef {null} GetOpenApiDocumentResponse */

/** @typedef {undefined} GetSystemRuntimeStatusRequest */

/** @typedef {RuntimeStatusResponse} GetSystemRuntimeStatusResponse */

/** @typedef {undefined} GetSystemHardwareRequest */

/** @typedef {HardwareSnapshotResponse} GetSystemHardwareResponse */

/** @typedef {GlobalBrightnessRequest} SetSystemGlobalBrightnessRequest */

/** @typedef {GlobalLightSnapshot} SetSystemGlobalBrightnessResponse */

/** @typedef {undefined} RequestSystemRebootRequest */

/** @typedef {AcceptedEnvelope} RequestSystemRebootResponse */

/** @typedef {undefined} RequestSystemRuntimeShutdownRequest */

/** @typedef {AcceptedEnvelope} RequestSystemRuntimeShutdownResponse */

/**
 * @typedef {object} GetPresetKeysRequest
 * @property {string} [startsWith]
 */

/** @typedef {PresetKeysResponse} GetPresetKeysResponse */

/** @typedef {undefined} DiscardRenderingDraftRequest */

/** @typedef {MutationEnvelope} DiscardRenderingDraftResponse */

/** @typedef {undefined} ApplyRenderingDraftRequest */

/** @typedef {MutationEnvelope} ApplyRenderingDraftResponse */

/**
 * @typedef {object} SetRenderingSegmentEffectStageRequest
 * @property {string} segmentKey
 * @property {number} stageIndex
 * @property {ConfiguredRenderEffectStage} effectStage
 */

/** @typedef {MutationEnvelope} SetRenderingSegmentEffectStageResponse */

/**
 * @typedef {object} RemoveRenderingSegmentEffectStageRequest
 * @property {string} segmentKey
 * @property {number} stageIndex
 */

/** @typedef {MutationEnvelope} RemoveRenderingSegmentEffectStageResponse */

/**
 * @typedef {object} ReplaceRenderingSegmentEffectStagesRequest
 * @property {string} segmentKey
 * @property {Array<ConfiguredRenderEffectStage>} effectStages
 */

/** @typedef {MutationEnvelope} ReplaceRenderingSegmentEffectStagesResponse */

/** @typedef {undefined} GetPaletteCatalogRequest */

/** @typedef {PaletteCatalogResponse} GetPaletteCatalogResponse */

/** @typedef {undefined} GetRenderingOutputsRequest */

/** @typedef {OutputsResponse} GetRenderingOutputsResponse */

/** @typedef {OutputDefinitionRequest} AddRenderingOutputRequest */

/** @typedef {MutationEnvelope} AddRenderingOutputResponse */

/**
 * @typedef {object} GetRenderingOutputRequest
 * @property {string} outputKey
 */

/** @typedef {OutputResponse} GetRenderingOutputResponse */

/**
 * @typedef {object} RemoveRenderingOutputRequest
 * @property {string} outputKey
 */

/** @typedef {MutationEnvelope} RemoveRenderingOutputResponse */

/**
 * @typedef {object} GetRenderingSegmentStateRequest
 * @property {string} segmentKey
 */

/** @typedef {SegmentStateResponse} GetRenderingSegmentStateResponse */

/**
 * @typedef {object} UpsertRenderingSegmentStateRequest
 * @property {string} segmentKey
 */

/** @typedef {MutationEnvelope} UpsertRenderingSegmentStateResponse */

/**
 * @typedef {object} RemoveRenderingSegmentStateRequest
 * @property {string} segmentKey
 */

/** @typedef {MutationEnvelope} RemoveRenderingSegmentStateResponse */

/** @typedef {undefined} GetEffectCatalogRequest */

/** @typedef {EffectCatalogResponse} GetEffectCatalogResponse */

/**
 * @typedef {object} SetRenderingSegmentRenderModeRequest
 * @property {string} segmentKey
 * @property {('off'|'effect'|'external')} renderMode
 */

/** @typedef {MutationEnvelope} SetRenderingSegmentRenderModeResponse */

/** @typedef {undefined} GetRenderingOutputCapabilitiesRequest */

/** @typedef {OutputCapabilitiesResponse} GetRenderingOutputCapabilitiesResponse */

/**
 * @typedef {object} GetRenderingSegmentDefinitionRequest
 * @property {string} segmentKey
 */

/** @typedef {SegmentDefinitionResponse} GetRenderingSegmentDefinitionResponse */

/**
 * @typedef {object} RemoveRenderingSegmentDefinitionRequest
 * @property {string} segmentKey
 */

/** @typedef {MutationEnvelope} RemoveRenderingSegmentDefinitionResponse */

/**
 * @typedef {object} GetPresetValueRequest
 * @property {string} presetKey
 */

/** @typedef {PresetValueResponse} GetPresetValueResponse */

/** @typedef {PresetMutationRequest} SetPresetValueRequest */

/** @typedef {PresetMutationResponse} SetPresetValueResponse */

/**
 * @typedef {object} RemovePresetValueRequest
 * @property {string} key
 */

/** @typedef {PresetMutationResponse} RemovePresetValueResponse */

/**
 * @typedef {object} SetRenderingSegmentPaletteRequest
 * @property {string} segmentKey
 * @property {string} paletteSource
 * @property {Array<NamedValue>} paletteParameters
 */

/** @typedef {MutationEnvelope} SetRenderingSegmentPaletteResponse */

/** @typedef {undefined} GetRenderingSegmentStatesRequest */

/** @typedef {SegmentStatesResponse} GetRenderingSegmentStatesResponse */

/** @typedef {undefined} GetRenderingSegmentsOverviewRequest */

/** @typedef {SegmentsOverviewResponse} GetRenderingSegmentsOverviewResponse */

/** @typedef {GlobalLightPowerRequest} SetSystemGlobalLightPowerRequest */

/** @typedef {GlobalLightSnapshot} SetSystemGlobalLightPowerResponse */

/** @typedef {SegmentDefinitionRequest} AddRenderingSegmentDefinitionRequest */

/** @typedef {MutationEnvelope} AddRenderingSegmentDefinitionResponse */

/**
 * @typedef {object} SetRenderingSegmentEnabledRequest
 * @property {string} segmentKey
 * @property {boolean} enabled
 */

/** @typedef {MutationEnvelope} SetRenderingSegmentEnabledResponse */

/** @typedef {undefined} GetSystemGlobalLightRequest */

/** @typedef {GlobalLightSnapshot} GetSystemGlobalLightResponse */

/**
 * @typedef {object} SetRenderingSegmentDisplayRequest
 * @property {string} segmentKey
 * @property {string} colors
 */

/** @typedef {MutationEnvelope} SetRenderingSegmentDisplayResponse */

function buildUrl(addressTemplate, parameters, payload)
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

function buildRequestBody(operation, payload)
{
  if (!operation?.bodyFields?.length)
  {
    return payload ?? {};
  }

  const body = {};
  for (const fieldName of operation.bodyFields)
  {
    if (payload && Object.prototype.hasOwnProperty.call(payload, fieldName))
    {
      body[fieldName] = payload[fieldName];
    }
  }
  return body;
}

async function readResponse(response)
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

function assignOperation(root, proxyPath, invoker)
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
    cursor[segment] = cursor[segment] || {};
    cursor = cursor[segment];
  }

  cursor[segments[segments.length - 1]] = invoker;
}

export class GeneratedApiClient
{
  constructor(options = {})
  {
    this.fetchImpl = options.fetchImpl || globalThis.fetch?.bind(globalThis);
    if (typeof this.fetchImpl !== 'function')
    {
      throw new Error('createApi requires a fetch implementation.');
    }

    for (const operation of Object.values(operationCatalog))
    {
      assignOperation(this, operation.proxyPath, this[operation.operationId].bind(this));
    }
  }

  async _invokeOperation(operation, payload = {})
  {
    const method = String(operation.bindingKind || 'rest.GET').split('.').pop() || 'GET';
    const url = buildUrl(operation.addressTemplate, operation.parameters, payload);
    const init = {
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

      const error = new Error(`${method} ${url} -> HTTP ${response.status}${detail ? `: ${detail}` : ''}`);
      error.status = response.status;
      throw error;
    }

    return readResponse(response);
  }

  /**
   * Get the emitted OpenAPI document.
   * @returns {Promise<GetOpenApiDocumentResponse>}
   */
  async getOpenApiDocument()
  {
    return this._invokeOperation(operationCatalog.getOpenApiDocument);
  }

  /**
   * Get runtime status.
   * @returns {Promise<GetSystemRuntimeStatusResponse>}
   */
  async getSystemRuntimeStatus()
  {
    return this._invokeOperation(operationCatalog.getSystemRuntimeStatus);
  }

  /**
   * Get hardware resource availability.
   * @returns {Promise<GetSystemHardwareResponse>}
   */
  async getSystemHardware()
  {
    return this._invokeOperation(operationCatalog.getSystemHardware);
  }

  /**
   * Set global brightness.
   * @param {SetSystemGlobalBrightnessRequest} payload
   * @returns {Promise<SetSystemGlobalBrightnessResponse>}
   */
  async setSystemGlobalBrightness(payload)
  {
    return this._invokeOperation(operationCatalog.setSystemGlobalBrightness, payload);
  }

  /**
   * Request device reboot.
   * @returns {Promise<RequestSystemRebootResponse>}
   */
  async requestSystemReboot()
  {
    return this._invokeOperation(operationCatalog.requestSystemReboot);
  }

  /**
   * Request orderly runtime shutdown.
   * @returns {Promise<RequestSystemRuntimeShutdownResponse>}
   */
  async requestSystemRuntimeShutdown()
  {
    return this._invokeOperation(operationCatalog.requestSystemRuntimeShutdown);
  }

  /**
   * List preset keys.
   * @param {GetPresetKeysRequest} [payload={}]
   * @returns {Promise<GetPresetKeysResponse>}
   */
  async getPresetKeys(payload = {})
  {
    return this._invokeOperation(operationCatalog.getPresetKeys, payload);
  }

  /**
   * discardRenderingDraft
   * @returns {Promise<DiscardRenderingDraftResponse>}
   */
  async discardRenderingDraft()
  {
    return this._invokeOperation(operationCatalog.discardRenderingDraft);
  }

  /**
   * applyRenderingDraft
   * @returns {Promise<ApplyRenderingDraftResponse>}
   */
  async applyRenderingDraft()
  {
    return this._invokeOperation(operationCatalog.applyRenderingDraft);
  }

  /**
   * setRenderingSegmentEffectStage
   * @param {SetRenderingSegmentEffectStageRequest} payload
   * @returns {Promise<SetRenderingSegmentEffectStageResponse>}
   */
  async setRenderingSegmentEffectStage(payload)
  {
    return this._invokeOperation(operationCatalog.setRenderingSegmentEffectStage, payload);
  }

  /**
   * removeRenderingSegmentEffectStage
   * @param {RemoveRenderingSegmentEffectStageRequest} payload
   * @returns {Promise<RemoveRenderingSegmentEffectStageResponse>}
   */
  async removeRenderingSegmentEffectStage(payload)
  {
    return this._invokeOperation(operationCatalog.removeRenderingSegmentEffectStage, payload);
  }

  /**
   * replaceRenderingSegmentEffectStages
   * @param {ReplaceRenderingSegmentEffectStagesRequest} payload
   * @returns {Promise<ReplaceRenderingSegmentEffectStagesResponse>}
   */
  async replaceRenderingSegmentEffectStages(payload)
  {
    return this._invokeOperation(operationCatalog.replaceRenderingSegmentEffectStages, payload);
  }

  /**
   * Get palette catalog.
   * @returns {Promise<GetPaletteCatalogResponse>}
   */
  async getPaletteCatalog()
  {
    return this._invokeOperation(operationCatalog.getPaletteCatalog);
  }

  /**
   * getRenderingOutputs
   * @returns {Promise<GetRenderingOutputsResponse>}
   */
  async getRenderingOutputs()
  {
    return this._invokeOperation(operationCatalog.getRenderingOutputs);
  }

  /**
   * addRenderingOutput
   * @param {AddRenderingOutputRequest} payload
   * @returns {Promise<AddRenderingOutputResponse>}
   */
  async addRenderingOutput(payload)
  {
    return this._invokeOperation(operationCatalog.addRenderingOutput, payload);
  }

  /**
   * getRenderingOutput
   * @param {GetRenderingOutputRequest} payload
   * @returns {Promise<GetRenderingOutputResponse>}
   */
  async getRenderingOutput(payload)
  {
    return this._invokeOperation(operationCatalog.getRenderingOutput, payload);
  }

  /**
   * removeRenderingOutput
   * @param {RemoveRenderingOutputRequest} payload
   * @returns {Promise<RemoveRenderingOutputResponse>}
   */
  async removeRenderingOutput(payload)
  {
    return this._invokeOperation(operationCatalog.removeRenderingOutput, payload);
  }

  /**
   * getRenderingSegmentState
   * @param {GetRenderingSegmentStateRequest} payload
   * @returns {Promise<GetRenderingSegmentStateResponse>}
   */
  async getRenderingSegmentState(payload)
  {
    return this._invokeOperation(operationCatalog.getRenderingSegmentState, payload);
  }

  /**
   * upsertRenderingSegmentState
   * @param {UpsertRenderingSegmentStateRequest} payload
   * @returns {Promise<UpsertRenderingSegmentStateResponse>}
   */
  async upsertRenderingSegmentState(payload)
  {
    return this._invokeOperation(operationCatalog.upsertRenderingSegmentState, payload);
  }

  /**
   * removeRenderingSegmentState
   * @param {RemoveRenderingSegmentStateRequest} payload
   * @returns {Promise<RemoveRenderingSegmentStateResponse>}
   */
  async removeRenderingSegmentState(payload)
  {
    return this._invokeOperation(operationCatalog.removeRenderingSegmentState, payload);
  }

  /**
   * Get effect catalog.
   * @returns {Promise<GetEffectCatalogResponse>}
   */
  async getEffectCatalog()
  {
    return this._invokeOperation(operationCatalog.getEffectCatalog);
  }

  /**
   * setRenderingSegmentRenderMode
   * @param {SetRenderingSegmentRenderModeRequest} payload
   * @returns {Promise<SetRenderingSegmentRenderModeResponse>}
   */
  async setRenderingSegmentRenderMode(payload)
  {
    return this._invokeOperation(operationCatalog.setRenderingSegmentRenderMode, payload);
  }

  /**
   * getRenderingOutputCapabilities
   * @returns {Promise<GetRenderingOutputCapabilitiesResponse>}
   */
  async getRenderingOutputCapabilities()
  {
    return this._invokeOperation(operationCatalog.getRenderingOutputCapabilities);
  }

  /**
   * getRenderingSegmentDefinition
   * @param {GetRenderingSegmentDefinitionRequest} payload
   * @returns {Promise<GetRenderingSegmentDefinitionResponse>}
   */
  async getRenderingSegmentDefinition(payload)
  {
    return this._invokeOperation(operationCatalog.getRenderingSegmentDefinition, payload);
  }

  /**
   * removeRenderingSegmentDefinition
   * @param {RemoveRenderingSegmentDefinitionRequest} payload
   * @returns {Promise<RemoveRenderingSegmentDefinitionResponse>}
   */
  async removeRenderingSegmentDefinition(payload)
  {
    return this._invokeOperation(operationCatalog.removeRenderingSegmentDefinition, payload);
  }

  /**
   * Get a preset value by key.
   * @param {GetPresetValueRequest} payload
   * @returns {Promise<GetPresetValueResponse>}
   */
  async getPresetValue(payload)
  {
    return this._invokeOperation(operationCatalog.getPresetValue, payload);
  }

  /**
   * Set a preset value by key.
   * @param {SetPresetValueRequest} payload
   * @returns {Promise<SetPresetValueResponse>}
   */
  async setPresetValue(payload)
  {
    return this._invokeOperation(operationCatalog.setPresetValue, payload);
  }

  /**
   * Remove a preset value by key.
   * @param {RemovePresetValueRequest} payload
   * @returns {Promise<RemovePresetValueResponse>}
   */
  async removePresetValue(payload)
  {
    return this._invokeOperation(operationCatalog.removePresetValue, payload);
  }

  /**
   * setRenderingSegmentPalette
   * @param {SetRenderingSegmentPaletteRequest} payload
   * @returns {Promise<SetRenderingSegmentPaletteResponse>}
   */
  async setRenderingSegmentPalette(payload)
  {
    return this._invokeOperation(operationCatalog.setRenderingSegmentPalette, payload);
  }

  /**
   * getRenderingSegmentStates
   * @returns {Promise<GetRenderingSegmentStatesResponse>}
   */
  async getRenderingSegmentStates()
  {
    return this._invokeOperation(operationCatalog.getRenderingSegmentStates);
  }

  /**
   * getRenderingSegmentsOverview
   * @returns {Promise<GetRenderingSegmentsOverviewResponse>}
   */
  async getRenderingSegmentsOverview()
  {
    return this._invokeOperation(operationCatalog.getRenderingSegmentsOverview);
  }

  /**
   * Set global light power state.
   * @param {SetSystemGlobalLightPowerRequest} payload
   * @returns {Promise<SetSystemGlobalLightPowerResponse>}
   */
  async setSystemGlobalLightPower(payload)
  {
    return this._invokeOperation(operationCatalog.setSystemGlobalLightPower, payload);
  }

  /**
   * addRenderingSegmentDefinition
   * @param {AddRenderingSegmentDefinitionRequest} payload
   * @returns {Promise<AddRenderingSegmentDefinitionResponse>}
   */
  async addRenderingSegmentDefinition(payload)
  {
    return this._invokeOperation(operationCatalog.addRenderingSegmentDefinition, payload);
  }

  /**
   * setRenderingSegmentEnabled
   * @param {SetRenderingSegmentEnabledRequest} payload
   * @returns {Promise<SetRenderingSegmentEnabledResponse>}
   */
  async setRenderingSegmentEnabled(payload)
  {
    return this._invokeOperation(operationCatalog.setRenderingSegmentEnabled, payload);
  }

  /**
   * Get global light state.
   * @returns {Promise<GetSystemGlobalLightResponse>}
   */
  async getSystemGlobalLight()
  {
    return this._invokeOperation(operationCatalog.getSystemGlobalLight);
  }

  /**
   * setRenderingSegmentDisplay
   * @param {SetRenderingSegmentDisplayRequest} payload
   * @returns {Promise<SetRenderingSegmentDisplayResponse>}
   */
  async setRenderingSegmentDisplay(payload)
  {
    return this._invokeOperation(operationCatalog.setRenderingSegmentDisplay, payload);
  }
}

export async function createGeneratedApi(options = {})
{
  return new GeneratedApiClient(options);
}

export { operationCatalog };
export default { GeneratedApiClient, createGeneratedApi, operationCatalog };
