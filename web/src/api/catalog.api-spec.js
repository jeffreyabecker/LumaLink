/* eslint-disable */
// AUTO-GENERATED FILE. DO NOT EDIT MANUALLY.
// Source: http://localhost:6402/api/control/catalog
import { createApi as createCatalogApi } from './catalog.js';

/**
 * @typedef {Object} ControlCatalogGetRequest
 * @property {*=} _ Reserved object payload
 */

/**
 * @typedef {Object} ControlCatalogGetResponseMessagesItemRequestSchema
 * @property {*=} _ Reserved object payload
 */

/**
 * @typedef {Object} ControlCatalogGetResponseMessagesItemResponseSchema
 * @property {*=} _ Reserved object payload
 */

/**
 * @typedef {Object} ControlCatalogGetResponseMessagesItemTransportBindingsItemParametersItem
 * @property {string} sourceKind
 * @property {string} sourceName
 * @property {string} payloadField
 * @property {boolean} required
 */

/**
 * @typedef {Object} ControlCatalogGetResponseMessagesItemTransportBindingsItem
 * @property {string} transportId
 * @property {string} bindingKind
 * @property {string} addressTemplate
 * @property {string} successSemantic
 * @property {Array<ControlCatalogGetResponseMessagesItemTransportBindingsItemParametersItem>} parameters
 */

/**
 * @typedef {Object} ControlCatalogGetResponseMessagesItem
 * @property {string} messageId
 * @property {ControlCatalogGetResponseMessagesItemRequestSchema} requestSchema
 * @property {ControlCatalogGetResponseMessagesItemResponseSchema} responseSchema
 * @property {Array<ControlCatalogGetResponseMessagesItemTransportBindingsItem>} transportBindings
 */

/**
 * @typedef {Object} ControlCatalogGetResponse
 * @property {number} schemaVersion
 * @property {number} registrationVersion
 * @property {Array<ControlCatalogGetResponseMessagesItem>} messages
 */

/**
 * @typedef {Object} EffectsCatalogGetResponseEffectsItemParametersItem
 * @property {*=} _ Reserved object payload
 */

/**
 * @typedef {Object} EffectsCatalogGetResponseEffectsItem
 * @property {string} id
 * @property {string} displayName
 * @property {string} sourceModule
 * @property {string} description
 * @property {string} tags
 * @property {Array<EffectsCatalogGetResponseEffectsItemParametersItem>} parameters
 */

/**
 * @typedef {Object} EffectsCatalogGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number} catalogVersion
 * @property {Array<EffectsCatalogGetResponseEffectsItem>} effects
 */

/**
 * @typedef {Object} PalettesCatalogGetResponsePalettesItemParametersItem
 * @property {*=} _ Reserved object payload
 */

/**
 * @typedef {Object} PalettesCatalogGetResponsePalettesItem
 * @property {string} id
 * @property {string} displayName
 * @property {Array<PalettesCatalogGetResponsePalettesItemParametersItem>} parameters
 */

/**
 * @typedef {Object} PalettesCatalogGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<PalettesCatalogGetResponsePalettesItem>} palettes
 */

/**
 * @typedef {Object} PresetsKeysGetRequest
 * @property {string=} startsWith
 */

/**
 * @typedef {Object} PresetsKeysGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<string>} keys
 */

/**
 * @typedef {Object} PresetsValueGetRequest
 * @property {string} presetKey
 */

/**
 * @typedef {Object} PresetsValueGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {string} key
 * @property {boolean} found
 * @property {string|null=} value
 */

/**
 * @typedef {Object} PresetsValueRemoveRequest
 * @property {string} key
 */

/**
 * @typedef {Object} PresetsValueRemoveResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {string} key
 */

/**
 * @typedef {Object} PresetsValueSetRequest
 * @property {string} key
 * @property {string} value
 */

/**
 * @typedef {Object} PresetsValueSetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {string} key
 */

/**
 * @typedef {Object} RenderingApplyRequest
 * @property {*=} _ Reserved object payload
 */

/**
 * @typedef {Object} RenderingApplyResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingDiscardRequest
 * @property {*=} _ Reserved object payload
 */

/**
 * @typedef {Object} RenderingDiscardResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingOutputCapabilitiesGetResponseCapabilitiesItemConfigSchema
 * @property {*=} _ Reserved object payload
 */

/**
 * @typedef {Object} RenderingOutputCapabilitiesGetResponseCapabilitiesItem
 * @property {string} type
 * @property {string} description
 * @property {RenderingOutputCapabilitiesGetResponseCapabilitiesItemConfigSchema} configSchema
 * @property {Array<string>} resourceHints
 */

/**
 * @typedef {Object} RenderingOutputCapabilitiesGetResponse
 * @property {number} schemaVersion
 * @property {number} capabilityVersion
 * @property {Array<RenderingOutputCapabilitiesGetResponseCapabilitiesItem>} capabilities
 */

/**
 * @typedef {Object} RenderingOutputAddRequestOutputOption1
 * @property {string} id - Unique key used to identify this output configuration.
 * @property {string} tp - Registered output type identifier for this configuration.
 * @property {number} len - Number of addressable pixels on this output.
 */

/**
 * @typedef {Object} RenderingOutputAddRequest
 * @property {RenderingOutputAddRequestOutputOption1} output
 */

/**
 * @typedef {Object} RenderingOutputAddResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingOutputGetRequest
 * @property {string} outputKey
 */

/**
 * @typedef {Object} RenderingOutputGetResponseOutputOption1
 * @property {string} id - Unique key used to identify this output configuration.
 * @property {string} tp - Registered output type identifier for this configuration.
 * @property {number} len - Number of addressable pixels on this output.
 */

/**
 * @typedef {Object} RenderingOutputGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {RenderingOutputGetResponseOutputOption1} output
 */

/**
 * @typedef {Object} RenderingOutputRemoveRequest
 * @property {string} outputKey
 */

/**
 * @typedef {Object} RenderingOutputRemoveResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingOutputsGetResponseOutputsItemOption1
 * @property {string} id - Unique key used to identify this output configuration.
 * @property {string} tp - Registered output type identifier for this configuration.
 * @property {number} len - Number of addressable pixels on this output.
 */

/**
 * @typedef {Object} RenderingOutputsGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<RenderingOutputsGetResponseOutputsItemOption1>} outputs
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionAddRequestSegmentRunsItem
 * @property {string} out
 * @property {number} ps
 * @property {number} pl
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionAddRequestSegment
 * @property {string} ttl
 * @property {string} id
 * @property {Array<RenderingSegmentDefinitionAddRequestSegmentRunsItem>} runs
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionAddRequest
 * @property {RenderingSegmentDefinitionAddRequestSegment} segment
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionAddResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionGetRequest
 * @property {string} segmentKey
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionGetResponseSegmentRunsItem
 * @property {string} out
 * @property {number} ps
 * @property {number} pl
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionGetResponseSegment
 * @property {string} ttl
 * @property {string} id
 * @property {Array<RenderingSegmentDefinitionGetResponseSegmentRunsItem>} runs
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {RenderingSegmentDefinitionGetResponseSegment} segment
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionRemoveRequest
 * @property {string} segmentKey
 */

/**
 * @typedef {Object} RenderingSegmentDefinitionRemoveResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStateDisplaySetRequest
 * @property {string} segmentKey
 * @property {string} colors - Encoded display colors in the form <component-order><bit-depth>:<base64>, for example rgb8:..., gbr16:..., or rgbcw8:.... Component order may use r, g, b, c, and w once each. 16-bit component values are big-endian.
 */

/**
 * @typedef {Object} RenderingSegmentStateDisplaySetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStageRemoveRequest
 * @property {string} segmentKey
 * @property {number} stageIndex
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStageRemoveResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStageSetRequestEffectStagePrmItem
 * @property {string} id
 * @property {boolean|string|number|number} val
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStageSetRequestEffectStage
 * @property {string} eid
 * @property {boolean} en
 * @property {Array<RenderingSegmentStateEffectStageSetRequestEffectStagePrmItem>} prm
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStageSetRequest
 * @property {string} segmentKey
 * @property {number} stageIndex
 * @property {RenderingSegmentStateEffectStageSetRequestEffectStage} effectStage
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStageSetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStagesSetRequestEffectStagesItemPrmItem
 * @property {string} id
 * @property {boolean|string|number|number} val
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStagesSetRequestEffectStagesItem
 * @property {string} eid
 * @property {boolean} en
 * @property {Array<RenderingSegmentStateEffectStagesSetRequestEffectStagesItemPrmItem>} prm
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStagesSetRequest
 * @property {string} segmentKey
 * @property {Array<RenderingSegmentStateEffectStagesSetRequestEffectStagesItem>} effectStages
 */

/**
 * @typedef {Object} RenderingSegmentStateEffectStagesSetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStateEnabledSetRequest
 * @property {string} segmentKey
 * @property {boolean} enabled
 */

/**
 * @typedef {Object} RenderingSegmentStateEnabledSetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStateGetRequest
 * @property {string} segmentKey
 */

/**
 * @typedef {Object} RenderingSegmentStateGetResponseSegmentPpItem
 * @property {string} id
 * @property {boolean|string|number|number} val
 */

/**
 * @typedef {Object} RenderingSegmentStateGetResponseSegmentStgItemPrmItem
 * @property {string} id
 * @property {boolean|string|number|number} val
 */

/**
 * @typedef {Object} RenderingSegmentStateGetResponseSegmentStgItem
 * @property {string} eid
 * @property {boolean} en
 * @property {Array<RenderingSegmentStateGetResponseSegmentStgItemPrmItem>} prm
 */

/**
 * @typedef {Object} RenderingSegmentStateGetResponseSegment
 * @property {string} seg
 * @property {boolean} en
 * @property {0|1|2|'off'|'effect'|'external'} rm
 * @property {string} pal
 * @property {Array<RenderingSegmentStateGetResponseSegmentPpItem>} pp
 * @property {Array<RenderingSegmentStateGetResponseSegmentStgItem>} stg
 */

/**
 * @typedef {Object} RenderingSegmentStateGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {RenderingSegmentStateGetResponseSegment} segment
 */

/**
 * @typedef {Object} RenderingSegmentStatePaletteSetRequestPaletteParametersItem
 * @property {string} id
 * @property {boolean|string|number|number} val
 */

/**
 * @typedef {Object} RenderingSegmentStatePaletteSetRequest
 * @property {string} segmentKey
 * @property {string} paletteSource
 * @property {Array<RenderingSegmentStatePaletteSetRequestPaletteParametersItem>=} paletteParameters
 */

/**
 * @typedef {Object} RenderingSegmentStatePaletteSetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStateRemoveRequest
 * @property {string} segmentKey
 */

/**
 * @typedef {Object} RenderingSegmentStateRemoveResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStateRenderModeSetRequest
 * @property {string} segmentKey
 * @property {'off'|'effect'|'external'} renderMode
 */

/**
 * @typedef {Object} RenderingSegmentStateRenderModeSetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStateUpsertRequest
 * @property {string} segmentKey
 */

/**
 * @typedef {Object} RenderingSegmentStateUpsertResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} RenderingSegmentStatesGetResponseSegmentsItemPpItem
 * @property {string} id
 * @property {boolean|string|number|number} val
 */

/**
 * @typedef {Object} RenderingSegmentStatesGetResponseSegmentsItemStgItemPrmItem
 * @property {string} id
 * @property {boolean|string|number|number} val
 */

/**
 * @typedef {Object} RenderingSegmentStatesGetResponseSegmentsItemStgItem
 * @property {string} eid
 * @property {boolean} en
 * @property {Array<RenderingSegmentStatesGetResponseSegmentsItemStgItemPrmItem>} prm
 */

/**
 * @typedef {Object} RenderingSegmentStatesGetResponseSegmentsItem
 * @property {string} seg
 * @property {boolean} en
 * @property {0|1|2|'off'|'effect'|'external'} rm
 * @property {string} pal
 * @property {Array<RenderingSegmentStatesGetResponseSegmentsItemPpItem>} pp
 * @property {Array<RenderingSegmentStatesGetResponseSegmentsItemStgItem>} stg
 */

/**
 * @typedef {Object} RenderingSegmentStatesGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<RenderingSegmentStatesGetResponseSegmentsItem>} segments
 */

/**
 * @typedef {Object} RenderingSegmentsOverviewGetResponseSegmentsItemSegmentRunsItem
 * @property {string} out
 * @property {number} ps
 * @property {number} pl
 */

/**
 * @typedef {Object} RenderingSegmentsOverviewGetResponseSegmentsItemSegment
 * @property {string} ttl
 * @property {string} id
 * @property {Array<RenderingSegmentsOverviewGetResponseSegmentsItemSegmentRunsItem>} runs
 */

/**
 * @typedef {Object} RenderingSegmentsOverviewGetResponseSegmentsItemActiveStatePpItem
 * @property {string} id
 * @property {boolean|string|number|number} val
 */

/**
 * @typedef {Object} RenderingSegmentsOverviewGetResponseSegmentsItemActiveStateStgItemPrmItem
 * @property {string} id
 * @property {boolean|string|number|number} val
 */

/**
 * @typedef {Object} RenderingSegmentsOverviewGetResponseSegmentsItemActiveStateStgItem
 * @property {string} eid
 * @property {boolean} en
 * @property {Array<RenderingSegmentsOverviewGetResponseSegmentsItemActiveStateStgItemPrmItem>} prm
 */

/**
 * @typedef {Object} RenderingSegmentsOverviewGetResponseSegmentsItemActiveState
 * @property {string} seg
 * @property {boolean} en
 * @property {0|1|2|'off'|'effect'|'external'} rm
 * @property {string} pal
 * @property {Array<RenderingSegmentsOverviewGetResponseSegmentsItemActiveStatePpItem>} pp
 * @property {Array<RenderingSegmentsOverviewGetResponseSegmentsItemActiveStateStgItem>} stg
 */

/**
 * @typedef {Object} RenderingSegmentsOverviewGetResponseSegmentsItem
 * @property {RenderingSegmentsOverviewGetResponseSegmentsItemSegment} segment
 * @property {boolean} active
 * @property {RenderingSegmentsOverviewGetResponseSegmentsItemActiveState=} activeState
 */

/**
 * @typedef {Object} RenderingSegmentsOverviewGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<RenderingSegmentsOverviewGetResponseSegmentsItem>} segments
 */

/**
 * @typedef {Object} SystemGlobalBrightnessSetRequest
 * @property {number} brightness
 */

/**
 * @typedef {Object} SystemGlobalBrightnessSetResponseBrightnessRange
 * @property {number} min
 * @property {number} max
 */

/**
 * @typedef {Object} SystemGlobalBrightnessSetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {'on'|'off'} power
 * @property {number} brightness
 * @property {SystemGlobalBrightnessSetResponseBrightnessRange} brightnessRange
 * @property {number=} transitionMs
 */

/**
 * @typedef {Object} SystemGlobalLightStateSetRequest
 * @property {'on'|'off'} state
 */

/**
 * @typedef {Object} SystemGlobalLightStateSetResponse
 * @property {'on'|'off'} state
 */

/**
 * @typedef {Object} SystemGlobalLightGetResponseBrightnessRange
 * @property {number} min
 * @property {number} max
 */

/**
 * @typedef {Object} SystemGlobalLightGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {'on'|'off'} power
 * @property {number} brightness
 * @property {SystemGlobalLightGetResponseBrightnessRange} brightnessRange
 * @property {number=} transitionMs
 */

/**
 * @typedef {Object} SystemHardwareGetResponseResourcePoolsItem
 * @property {string} resourceType
 * @property {number} totalCount
 * @property {number} allocatedCount
 * @property {number} availableCount
 * @property {boolean} individuallyAddressable
 */

/**
 * @typedef {Object} SystemHardwareGetResponseAllocationsItem
 * @property {string} resourceType
 * @property {number} index
 * @property {string} owner
 * @property {string} ownerKey
 * @property {string} purpose
 */

/**
 * @typedef {Object} SystemHardwareGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {Array<SystemHardwareGetResponseResourcePoolsItem>} resourcePools
 * @property {Array<SystemHardwareGetResponseAllocationsItem>} allocations
 */

/**
 * @typedef {Object} SystemRebootResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} SystemRuntimeShutdownResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {number=} previousStateVersion
 */

/**
 * @typedef {Object} SystemRuntimeStatusGetResponse
 * @property {number} schemaVersion
 * @property {number} stateVersion
 * @property {string} lifecycleState
 * @property {boolean} ready
 * @property {boolean} degraded
 * @property {number} millisecondsPerTick - Render tick period in milliseconds; clients may surface this as the ms_per_tick device constant.
 * @property {Array<string>} degradedReasons
 */

/**
 * Flat API manifest derived from control catalog message registrations.
 * Each entry maps a callable helper name to message id and transport metadata.
 */
export const catalogApiManifest = {
  "controlCatalogGet": { messageId: "control.catalog.get", proxyPath: "control.catalog.get", bindingKind: "rest.GET", addressTemplate: "/control/catalog" },
  "effectsCatalogGet": { messageId: "effects.catalog.get", proxyPath: "effects.catalog.get", bindingKind: "rest.GET", addressTemplate: "/effects" },
  "palettesCatalogGet": { messageId: "palettes.catalog.get", proxyPath: "palettes.catalog.get", bindingKind: "rest.GET", addressTemplate: "/palettes" },
  "presetsKeysGet": { messageId: "presets.keys.get", proxyPath: "presets.keys.get", bindingKind: "rest.GET", addressTemplate: "/presets/keys" },
  "presetsValueGet": { messageId: "presets.value.get", proxyPath: "presets.value.get", bindingKind: "rest.GET", addressTemplate: "/presets/value/item" },
  "presetsValueRemove": { messageId: "presets.value.remove", proxyPath: "presets.value.remove", bindingKind: "rest.DELETE", addressTemplate: "/presets/value/remove" },
  "presetsValueSet": { messageId: "presets.value.set", proxyPath: "presets.value.set", bindingKind: "rest.PUT", addressTemplate: "/presets/value/set" },
  "renderingApply": { messageId: "rendering.apply", proxyPath: "rendering.apply", bindingKind: "rest.POST", addressTemplate: "/rendering/apply" },
  "renderingDiscard": { messageId: "rendering.discard", proxyPath: "rendering.discard", bindingKind: "rest.POST", addressTemplate: "/rendering/discard" },
  "renderingOutputCapabilitiesGet": { messageId: "rendering.output-capabilities.get", proxyPath: "rendering.outputCapabilities.get", bindingKind: "rest.GET", addressTemplate: "/rendering/output-capabilities" },
  "renderingOutputAdd": { messageId: "rendering.output.add", proxyPath: "rendering.output.add", bindingKind: "rest.POST", addressTemplate: "/rendering/outputs" },
  "renderingOutputGet": { messageId: "rendering.output.get", proxyPath: "rendering.output.get", bindingKind: "rest.GET", addressTemplate: "/rendering/output/item" },
  "renderingOutputRemove": { messageId: "rendering.output.remove", proxyPath: "rendering.output.remove", bindingKind: "rest.DELETE", addressTemplate: "/rendering/output" },
  "renderingOutputsGet": { messageId: "rendering.outputs.get", proxyPath: "rendering.outputs.get", bindingKind: "rest.GET", addressTemplate: "/rendering/outputs" },
  "renderingSegmentDefinitionAdd": { messageId: "rendering.segment-definition.add", proxyPath: "rendering.segmentDefinition.add", bindingKind: "rest.POST", addressTemplate: "/rendering/segments" },
  "renderingSegmentDefinitionGet": { messageId: "rendering.segment-definition.get", proxyPath: "rendering.segmentDefinition.get", bindingKind: "rest.GET", addressTemplate: "/rendering/segment-definition/item" },
  "renderingSegmentDefinitionRemove": { messageId: "rendering.segment-definition.remove", proxyPath: "rendering.segmentDefinition.remove", bindingKind: "rest.DELETE", addressTemplate: "/rendering/segment-definition" },
  "renderingSegmentStateDisplaySet": { messageId: "rendering.segment-state.display.set", proxyPath: "rendering.segmentState.display.set", bindingKind: "rest.PUT", addressTemplate: "/rendering/segment-state/display" },
  "renderingSegmentStateEffectStageRemove": { messageId: "rendering.segment-state.effect-stage.remove", proxyPath: "rendering.segmentState.effectStage.remove", bindingKind: "rest.DELETE", addressTemplate: "/rendering/segment-state/effect-stage" },
  "renderingSegmentStateEffectStageSet": { messageId: "rendering.segment-state.effect-stage.set", proxyPath: "rendering.segmentState.effectStage.set", bindingKind: "rest.PUT", addressTemplate: "/rendering/segment-state/effect-stage/set" },
  "renderingSegmentStateEffectStagesSet": { messageId: "rendering.segment-state.effect-stages.set", proxyPath: "rendering.segmentState.effectStages.set", bindingKind: "rest.PUT", addressTemplate: "/rendering/segment-state/effect-stages" },
  "renderingSegmentStateEnabledSet": { messageId: "rendering.segment-state.enabled.set", proxyPath: "rendering.segmentState.enabled.set", bindingKind: "rest.PUT", addressTemplate: "/rendering/segment-state/enabled" },
  "renderingSegmentStateGet": { messageId: "rendering.segment-state.get", proxyPath: "rendering.segmentState.get", bindingKind: "rest.GET", addressTemplate: "/rendering/segment-state/item" },
  "renderingSegmentStatePaletteSet": { messageId: "rendering.segment-state.palette.set", proxyPath: "rendering.segmentState.palette.set", bindingKind: "rest.PUT", addressTemplate: "/rendering/segment-state/palette" },
  "renderingSegmentStateRemove": { messageId: "rendering.segment-state.remove", proxyPath: "rendering.segmentState.remove", bindingKind: "rest.DELETE", addressTemplate: "/rendering/segment-state" },
  "renderingSegmentStateRenderModeSet": { messageId: "rendering.segment-state.render-mode.set", proxyPath: "rendering.segmentState.renderMode.set", bindingKind: "rest.PUT", addressTemplate: "/rendering/segment-state/render-mode" },
  "renderingSegmentStateUpsert": { messageId: "rendering.segment-state.upsert", proxyPath: "rendering.segmentState.upsert", bindingKind: "rest.PUT", addressTemplate: "/rendering/segment-state/upsert" },
  "renderingSegmentStatesGet": { messageId: "rendering.segment-states.get", proxyPath: "rendering.segmentStates.get", bindingKind: "rest.GET", addressTemplate: "/rendering/segment-states" },
  "renderingSegmentsOverviewGet": { messageId: "rendering.segments.overview.get", proxyPath: "rendering.segments.overview.get", bindingKind: "rest.GET", addressTemplate: "/rendering/segments/overview" },
  "systemGlobalBrightnessSet": { messageId: "system.global-brightness.set", proxyPath: "system.globalBrightness.set", bindingKind: "rest.POST", addressTemplate: "/system/global-brightness" },
  "systemGlobalLightStateSet": { messageId: "system.global-light-state.set", proxyPath: "system.globalLightState.set", bindingKind: "rest.POST", addressTemplate: "/system/global-light-state" },
  "systemGlobalLightGet": { messageId: "system.global-light.get", proxyPath: "system.globalLight.get", bindingKind: "rest.GET", addressTemplate: "/system/global-light" },
  "systemHardwareGet": { messageId: "system.hardware.get", proxyPath: "system.hardware.get", bindingKind: "rest.GET", addressTemplate: "/system/hardware" },
  "systemReboot": { messageId: "system.reboot", proxyPath: "system.reboot", bindingKind: "rest.POST", addressTemplate: "/system/reboot" },
  "systemRuntimeShutdown": { messageId: "system.runtime.shutdown", proxyPath: "system.runtime.shutdown", bindingKind: "rest.POST", addressTemplate: "/system/runtime/shutdown" },
  "systemRuntimeStatusGet": { messageId: "system.runtime.status.get", proxyPath: "system.runtime.status.get", bindingKind: "rest.GET", addressTemplate: "/system/runtime/status" },
};

/**
 * @typedef {Object} CatalogApiSpec
 * @property {(payload=: ControlCatalogGetRequest) => Promise<ControlCatalogGetResponse>} controlCatalogGet - control.catalog.get [rest.GET /control/catalog]
 * @property {(payload=: Object) => Promise<EffectsCatalogGetResponse>} effectsCatalogGet - effects.catalog.get [rest.GET /effects]
 * @property {(payload=: Object) => Promise<PalettesCatalogGetResponse>} palettesCatalogGet - palettes.catalog.get [rest.GET /palettes]
 * @property {(payload: PresetsKeysGetRequest) => Promise<PresetsKeysGetResponse>} presetsKeysGet - presets.keys.get [rest.GET /presets/keys]
 * @property {(payload: PresetsValueGetRequest) => Promise<PresetsValueGetResponse>} presetsValueGet - presets.value.get [rest.GET /presets/value/item]
 * @property {(payload: PresetsValueRemoveRequest) => Promise<PresetsValueRemoveResponse>} presetsValueRemove - presets.value.remove [rest.DELETE /presets/value/remove]
 * @property {(payload: PresetsValueSetRequest) => Promise<PresetsValueSetResponse>} presetsValueSet - presets.value.set [rest.PUT /presets/value/set]
 * @property {(payload=: RenderingApplyRequest) => Promise<RenderingApplyResponse>} renderingApply - rendering.apply [rest.POST /rendering/apply]
 * @property {(payload=: RenderingDiscardRequest) => Promise<RenderingDiscardResponse>} renderingDiscard - rendering.discard [rest.POST /rendering/discard]
 * @property {(payload=: Object) => Promise<RenderingOutputCapabilitiesGetResponse>} renderingOutputCapabilitiesGet - rendering.output-capabilities.get [rest.GET /rendering/output-capabilities]
 * @property {(payload: RenderingOutputAddRequest) => Promise<RenderingOutputAddResponse>} renderingOutputAdd - rendering.output.add [rest.POST /rendering/outputs]
 * @property {(payload: RenderingOutputGetRequest) => Promise<RenderingOutputGetResponse>} renderingOutputGet - rendering.output.get [rest.GET /rendering/output/item]
 * @property {(payload: RenderingOutputRemoveRequest) => Promise<RenderingOutputRemoveResponse>} renderingOutputRemove - rendering.output.remove [rest.DELETE /rendering/output]
 * @property {(payload=: Object) => Promise<RenderingOutputsGetResponse>} renderingOutputsGet - rendering.outputs.get [rest.GET /rendering/outputs]
 * @property {(payload: RenderingSegmentDefinitionAddRequest) => Promise<RenderingSegmentDefinitionAddResponse>} renderingSegmentDefinitionAdd - rendering.segment-definition.add [rest.POST /rendering/segments]
 * @property {(payload: RenderingSegmentDefinitionGetRequest) => Promise<RenderingSegmentDefinitionGetResponse>} renderingSegmentDefinitionGet - rendering.segment-definition.get [rest.GET /rendering/segment-definition/item]
 * @property {(payload: RenderingSegmentDefinitionRemoveRequest) => Promise<RenderingSegmentDefinitionRemoveResponse>} renderingSegmentDefinitionRemove - rendering.segment-definition.remove [rest.DELETE /rendering/segment-definition]
 * @property {(payload: RenderingSegmentStateDisplaySetRequest) => Promise<RenderingSegmentStateDisplaySetResponse>} renderingSegmentStateDisplaySet - rendering.segment-state.display.set [rest.PUT /rendering/segment-state/display]
 * @property {(payload: RenderingSegmentStateEffectStageRemoveRequest) => Promise<RenderingSegmentStateEffectStageRemoveResponse>} renderingSegmentStateEffectStageRemove - rendering.segment-state.effect-stage.remove [rest.DELETE /rendering/segment-state/effect-stage]
 * @property {(payload: RenderingSegmentStateEffectStageSetRequest) => Promise<RenderingSegmentStateEffectStageSetResponse>} renderingSegmentStateEffectStageSet - rendering.segment-state.effect-stage.set [rest.PUT /rendering/segment-state/effect-stage/set]
 * @property {(payload: RenderingSegmentStateEffectStagesSetRequest) => Promise<RenderingSegmentStateEffectStagesSetResponse>} renderingSegmentStateEffectStagesSet - rendering.segment-state.effect-stages.set [rest.PUT /rendering/segment-state/effect-stages]
 * @property {(payload: RenderingSegmentStateEnabledSetRequest) => Promise<RenderingSegmentStateEnabledSetResponse>} renderingSegmentStateEnabledSet - rendering.segment-state.enabled.set [rest.PUT /rendering/segment-state/enabled]
 * @property {(payload: RenderingSegmentStateGetRequest) => Promise<RenderingSegmentStateGetResponse>} renderingSegmentStateGet - rendering.segment-state.get [rest.GET /rendering/segment-state/item]
 * @property {(payload: RenderingSegmentStatePaletteSetRequest) => Promise<RenderingSegmentStatePaletteSetResponse>} renderingSegmentStatePaletteSet - rendering.segment-state.palette.set [rest.PUT /rendering/segment-state/palette]
 * @property {(payload: RenderingSegmentStateRemoveRequest) => Promise<RenderingSegmentStateRemoveResponse>} renderingSegmentStateRemove - rendering.segment-state.remove [rest.DELETE /rendering/segment-state]
 * @property {(payload: RenderingSegmentStateRenderModeSetRequest) => Promise<RenderingSegmentStateRenderModeSetResponse>} renderingSegmentStateRenderModeSet - rendering.segment-state.render-mode.set [rest.PUT /rendering/segment-state/render-mode]
 * @property {(payload: RenderingSegmentStateUpsertRequest) => Promise<RenderingSegmentStateUpsertResponse>} renderingSegmentStateUpsert - rendering.segment-state.upsert [rest.PUT /rendering/segment-state/upsert]
 * @property {(payload=: Object) => Promise<RenderingSegmentStatesGetResponse>} renderingSegmentStatesGet - rendering.segment-states.get [rest.GET /rendering/segment-states]
 * @property {(payload=: Object) => Promise<RenderingSegmentsOverviewGetResponse>} renderingSegmentsOverviewGet - rendering.segments.overview.get [rest.GET /rendering/segments/overview]
 * @property {(payload: SystemGlobalBrightnessSetRequest) => Promise<SystemGlobalBrightnessSetResponse>} systemGlobalBrightnessSet - system.global-brightness.set [rest.POST /system/global-brightness]
 * @property {(payload: SystemGlobalLightStateSetRequest) => Promise<SystemGlobalLightStateSetResponse>} systemGlobalLightStateSet - system.global-light-state.set [rest.POST /system/global-light-state]
 * @property {(payload=: Object) => Promise<SystemGlobalLightGetResponse>} systemGlobalLightGet - system.global-light.get [rest.GET /system/global-light]
 * @property {(payload=: Object) => Promise<SystemHardwareGetResponse>} systemHardwareGet - system.hardware.get [rest.GET /system/hardware]
 * @property {(payload=: Object) => Promise<SystemRebootResponse>} systemReboot - system.reboot [rest.POST /system/reboot]
 * @property {(payload=: Object) => Promise<SystemRuntimeShutdownResponse>} systemRuntimeShutdown - system.runtime.shutdown [rest.POST /system/runtime/shutdown]
 * @property {(payload=: Object) => Promise<SystemRuntimeStatusGetResponse>} systemRuntimeStatusGet - system.runtime.status.get [rest.GET /system/runtime/status]
 */

/**
 * @returns {CatalogApiSpec}
 */
export function createApi()
{
  return createCatalogApi();
}

export { createCatalogApi };
