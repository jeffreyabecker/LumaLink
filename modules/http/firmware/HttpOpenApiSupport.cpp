#include "modules/http/firmware/HttpOpenApiSupport.h"

#include <string>

namespace PicoLED::HttpOpenApiSupport
{

namespace
{

constexpr const char* JsonContentType = "application/json";

constexpr const char* CommonSchemasJson = R"json({
    "ProblemResponse": {
        "type": "object",
        "required": ["code", "message"],
        "properties": {
            "code": {
                "type": "string"
            },
            "message": {
                "type": "string"
            }
        }
    },
    "AcceptedEnvelope": {
        "type": "object",
        "required": ["schemaVersion", "outcome"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "outcome": {
                "type": "string",
                "const": "accepted"
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "previousStateVersion": {
                "type": "integer",
                "minimum": 0
            }
        }
    },
    "MutationEnvelope": {
        "type": "object",
        "required": ["schemaVersion", "outcome", "stateVersion"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "outcome": {
                "type": "string",
                "enum": ["created", "updated", "deleted", "applied", "discarded", "noChange"]
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "previousStateVersion": {
                "type": "integer",
                "minimum": 0
            }
        }
    },
    "ScalarValue": {
        "oneOf": [
            {
                "type": "string"
            },
            {
                "type": "integer"
            },
            {
                "type": "number"
            },
            {
                "type": "boolean"
            },
            {
                "type": "object",
                "additionalProperties": true
            },
            {
                "type": "array",
                "items": {}
            },
            {
                "type": "null"
            }
        ]
    },
    "NamedValue": {
        "type": "object",
        "required": ["id", "value"],
        "properties": {
            "id": {
                "type": "string"
            },
            "value": {
                "$ref": "#/components/schemas/ScalarValue"
            }
        }
    }
})json";

constexpr const char* CatalogSchemasJson = R"json({
    "EffectParameterOption": {
        "type": "object",
        "required": ["id", "displayName"],
        "properties": {
            "id": {
                "type": "string"
            },
            "displayName": {
                "type": "string"
            }
        }
    },
    "EffectParameterDescriptor": {
        "type": "object",
        "required": ["id", "displayName", "icon", "valueType", "controlType", "initialValue", "minValue", "maxValue", "options"],
        "properties": {
            "id": {
                "type": "string"
            },
            "displayName": {
                "type": "string"
            },
            "icon": {
                "type": "string"
            },
            "valueType": {
                "type": "string"
            },
            "controlType": {
                "type": "string"
            },
            "initialValue": {
                "$ref": "#/components/schemas/ScalarValue"
            },
            "minValue": {
                "$ref": "#/components/schemas/ScalarValue"
            },
            "maxValue": {
                "$ref": "#/components/schemas/ScalarValue"
            },
            "options": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/EffectParameterOption"
                }
            },
            "unit": {
                "type": "string"
            }
        }
    },
    "EffectCatalogEntry": {
        "type": "object",
        "required": ["id", "displayName", "sourceModule", "description", "tags", "parameters"],
        "properties": {
            "id": {
                "type": "string"
            },
            "displayName": {
                "type": "string"
            },
            "sourceModule": {
                "type": "string"
            },
            "description": {
                "type": "string"
            },
            "tags": {
                "type": "array",
                "items": {
                    "type": "string"
                }
            },
            "parameters": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/EffectParameterDescriptor"
                }
            }
        }
    },
    "EffectCatalogResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "catalogVersion", "effects"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "catalogVersion": {
                "type": "integer",
                "minimum": 0
            },
            "effects": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/EffectCatalogEntry"
                }
            }
        }
    },
    "PaletteCatalogEntry": {
        "type": "object",
        "required": ["id", "displayName", "parameters"],
        "properties": {
            "id": {
                "type": "string"
            },
            "displayName": {
                "type": "string"
            },
            "parameters": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/EffectParameterDescriptor"
                }
            }
        }
    },
    "PaletteCatalogResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "palettes"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "palettes": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/PaletteCatalogEntry"
                }
            }
        }
    },
    "StoppedPaletteRecord": {
        "type": "object",
        "required": ["id", "displayName", "stops"],
        "properties": {
            "id": {
                "type": "string"
            },
            "displayName": {
                "type": "string"
            },
            "stops": {
                "type": "string"
            }
        }
    },
    "StoppedPaletteListResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "palettes"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "palettes": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/StoppedPaletteRecord"
                }
            }
        }
    },
    "StoppedPaletteItemResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "palette"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "palette": {
                "$ref": "#/components/schemas/StoppedPaletteRecord"
            }
        }
    },
    "StoppedPaletteMutationRequest": {
        "type": "object",
        "required": ["id", "displayName", "stops"],
        "properties": {
            "id": {
                "type": "string"
            },
            "displayName": {
                "type": "string"
            },
            "stops": {
                "type": "string"
            }
        }
    },
    "StoppedPaletteMutationResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "paletteId"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "paletteId": {
                "type": "string"
            }
        }
    },
    "HomepagePaletteCurationRequest": {
        "type": "object",
        "required": ["paletteIds"],
        "properties": {
            "paletteIds": {
                "type": "array",
                "items": {
                    "type": "string"
                }
            }
        }
    },
    "HomepagePaletteCurationResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "paletteIds"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "paletteIds": {
                "type": "array",
                "items": {
                    "type": "string"
                }
            }
        }
    }
})json";

constexpr const char* PresetSchemasJson = R"json({
    "PresetKeysResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "keys"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "keys": {
                "type": "array",
                "items": {
                    "type": "string"
                }
            }
        }
    },
    "PresetValueResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "key", "found", "value"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "key": {
                "type": "string"
            },
            "found": {
                "type": "boolean"
            },
            "value": {
                "oneOf": [
                    {
                        "type": "string"
                    },
                    {
                        "type": "null"
                    }
                ]
            }
        }
    },
    "PresetMutationRequest": {
        "type": "object",
        "required": ["key", "value"],
        "properties": {
            "key": {
                "type": "string"
            },
            "value": {
                "$ref": "#/components/schemas/ScalarValue"
            }
        }
    },
    "PresetMutationResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "key"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "key": {
                "type": "string"
            }
        }
    }
})json";

constexpr const char* SceneSchemasJson = R"json({
    "SceneLookupChoiceValue": {
        "oneOf": [
            {
                "type": "string"
            },
            {
                "type": "integer"
            },
            {
                "type": "number"
            }
        ]
    },
    "SceneLookupChoice": {
        "type": "object",
        "required": ["displayName", "value"],
        "properties": {
            "displayName": {
                "type": "string"
            },
            "value": {
                "$ref": "#/components/schemas/SceneLookupChoiceValue"
            }
        }
    },
    "SceneBuiltInLookupDefinition": {
        "type": "object",
        "required": ["builtInType", "choices"],
        "properties": {
            "builtInType": {
                "type": "string"
            },
            "choices": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/SceneLookupChoice"
                }
            }
        }
    },
    "SceneAbstractParameterDescriptor": {
        "type": "object",
        "required": ["id", "displayName", "type"],
        "properties": {
            "id": {
                "type": "string"
            },
            "displayName": {
                "type": "string"
            },
            "type": {
                "type": "string",
                "enum": ["Slider", "Toggle", "Select", "Lookup"]
            },
            "minValue": {
                "type": "integer"
            },
            "maxValue": {
                "type": "integer"
            },
            "defaultValue": {
                "type": "integer"
            },
            "choices": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/SceneLookupChoice"
                }
            },
            "defaultChoice": {
                "type": "integer",
                "minimum": 0
            },
            "builtInType": {
                "type": "string"
            },
            "unit": {
                "type": "string"
            },
            "icon": {
                "type": "string"
            }
        }
    },
    "SceneExpressionValue": {
        "type": "object",
        "required": ["expr"],
        "properties": {
            "expr": {
                "type": "string"
            }
        }
    },
    "SceneReferenceValue": {
        "type": "object",
        "required": ["ref"],
        "properties": {
            "ref": {
                "type": "string"
            }
        }
    },
    "SceneStageParameterValue": {
        "oneOf": [
            {
                "$ref": "#/components/schemas/ScalarValue"
            },
            {
                "$ref": "#/components/schemas/SceneExpressionValue"
            },
            {
                "$ref": "#/components/schemas/SceneReferenceValue"
            }
        ]
    },
    "SceneStageParameters": {
        "type": "object",
        "additionalProperties": {
            "$ref": "#/components/schemas/SceneStageParameterValue"
        }
    },
    "SceneStageRecord": {
        "type": "object",
        "required": ["stageIndex", "effectId", "parameters"],
        "properties": {
            "stageIndex": {
                "type": "integer",
                "minimum": 0
            },
            "effectId": {
                "type": "string"
            },
            "parameters": {
                "$ref": "#/components/schemas/SceneStageParameters"
            }
        }
    },
    "SceneDefinitionRecord": {
        "type": "object",
        "required": ["schemaVersion", "kind", "id", "displayName", "description", "tags", "version", "abstractParameters", "stages"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "kind": {
                "type": "string",
                "const": "scene-definition"
            },
            "id": {
                "type": "string"
            },
            "displayName": {
                "type": "string"
            },
            "description": {
                "type": "string"
            },
            "tags": {
                "type": "array",
                "items": {
                    "type": "string"
                }
            },
            "version": {
                "type": "integer",
                "minimum": 1
            },
            "abstractParameters": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/SceneAbstractParameterDescriptor"
                }
            },
            "stages": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/SceneStageRecord"
                }
            }
        }
    },
    "SceneLibraryListResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "scenes"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "scenes": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/SceneDefinitionRecord"
                }
            }
        }
    },
    "SceneLibraryItemResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "scene"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "scene": {
                "$ref": "#/components/schemas/SceneDefinitionRecord"
            }
        }
    },
    "SceneMutationResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "sceneId"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "sceneId": {
                "type": "string"
            }
        }
    },
    "SceneApplyRequest": {
        "type": "object",
        "required": ["sceneId", "segmentKeys"],
        "properties": {
            "sceneId": {
                "type": "string"
            },
            "segmentKeys": {
                "type": "array",
                "minItems": 1,
                "items": {
                    "type": "string"
                }
            },
            "abstractParameters": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/NamedValue"
                }
            }
        }
    },
    "SceneBuiltInLookupListResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "builtInLookups"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "builtInLookups": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/SceneBuiltInLookupDefinition"
                }
            }
        }
    },
    "HomepageSceneCurationRequest": {
        "type": "object",
        "required": ["sceneIds"],
        "properties": {
            "sceneIds": {
                "type": "array",
                "items": {
                    "type": "string"
                }
            }
        }
    },
    "HomepageSceneCurationResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "sceneIds"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "sceneIds": {
                "type": "array",
                "items": {
                    "type": "string"
                }
            }
        }
    }
})json";

constexpr const char* SystemSchemasJson = R"json({
    "RuntimeStatusResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "lifecycleState", "ready", "degraded", "millisecondsPerTick", "degradedReasons"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "lifecycleState": {
                "type": "string"
            },
            "ready": {
                "type": "boolean"
            },
            "degraded": {
                "type": "boolean"
            },
            "millisecondsPerTick": {
                "type": "integer",
                "minimum": 0
            },
            "degradedReasons": {
                "type": "array",
                "items": {
                    "type": "string"
                }
            }
        }
    },
    "BrightnessRange": {
        "type": "object",
        "required": ["min", "max"],
        "properties": {
            "min": {
                "type": "integer",
                "minimum": 0
            },
            "max": {
                "type": "integer",
                "minimum": 0
            }
        }
    },
    "GlobalLightSnapshot": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "power", "brightness", "brightnessRange"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "power": {
                "type": "string",
                "enum": ["on", "off"]
            },
            "brightness": {
                "type": "integer",
                "minimum": 0,
                "maximum": 255
            },
            "brightnessRange": {
                "$ref": "#/components/schemas/BrightnessRange"
            }
        }
    },
    "GlobalLightPowerRequest": {
        "type": "object",
        "required": ["state"],
        "properties": {
            "state": {
                "type": "string",
                "enum": ["on", "off"]
            }
        }
    },
    "GlobalBrightnessRequest": {
        "type": "object",
        "required": ["brightness"],
        "properties": {
            "brightness": {
                "type": "integer",
                "minimum": 0,
                "maximum": 255
            }
        }
    },
    "HardwareResourcePool": {
        "type": "object",
        "required": ["resourceType", "totalCount", "allocatedCount", "availableCount", "individuallyAddressable"],
        "properties": {
            "resourceType": {
                "type": "string"
            },
            "totalCount": {
                "type": "integer",
                "minimum": 0
            },
            "allocatedCount": {
                "type": "integer",
                "minimum": 0
            },
            "availableCount": {
                "type": "integer",
                "minimum": 0
            },
            "individuallyAddressable": {
                "type": "boolean"
            }
        }
    },
    "HardwareAllocation": {
        "type": "object",
        "required": ["resourceType", "index", "owner", "ownerKey", "purpose"],
        "properties": {
            "resourceType": {
                "type": "string"
            },
            "index": {
                "type": "integer",
                "minimum": 0
            },
            "owner": {
                "type": "string"
            },
            "ownerKey": {
                "type": "string"
            },
            "purpose": {
                "type": "string"
            }
        }
    },
    "HardwareSnapshotResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "resourcePools", "allocations"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "resourcePools": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/HardwareResourcePool"
                }
            },
            "allocations": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/HardwareAllocation"
                }
            }
        }
    }
})json";

constexpr const char* RenderingSchemasJson = R"json({
    "OutputConfig": {
        "type": "object",
        "additionalProperties": true
    },
    "OutputDefinition": {
        "type": "object",
        "required": ["outputKey", "title", "type", "length", "config"],
        "properties": {
            "outputKey": {
                "type": "string"
            },
            "title": {
                "type": "string"
            },
            "type": {
                "type": "string"
            },
            "length": {
                "type": "integer",
                "minimum": 1
            },
            "config": {
                "$ref": "#/components/schemas/OutputConfig"
            }
        }
    },
    "OutputDefinitionRequest": {
        "type": "object",
        "required": ["output"],
        "properties": {
            "output": {
                "$ref": "#/components/schemas/OutputDefinition"
            }
        }
    },
    "OutputsResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "outputs"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "outputs": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/OutputDefinition"
                }
            }
        }
    },
    "OutputResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "output"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "output": {
                "$ref": "#/components/schemas/OutputDefinition"
            }
        }
    },
    "SegmentRun": {
        "type": "object",
        "required": ["outputKey", "pixelStart", "pixelLength"],
        "properties": {
            "outputKey": {
                "type": "string"
            },
            "pixelStart": {
                "type": "integer",
                "minimum": 0
            },
            "pixelLength": {
                "type": "integer",
                "minimum": 1
            }
        }
    },
    "SegmentDefinition": {
        "type": "object",
        "required": ["segmentKey", "title", "runs"],
        "properties": {
            "segmentKey": {
                "type": "string"
            },
            "title": {
                "type": "string"
            },
            "runs": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/SegmentRun"
                }
            }
        }
    },
    "SegmentDefinitionRequest": {
        "type": "object",
        "required": ["segment"],
        "properties": {
            "segment": {
                "$ref": "#/components/schemas/SegmentDefinition"
            }
        }
    },
    "SegmentDefinitionResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "segment"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "segment": {
                "$ref": "#/components/schemas/SegmentDefinition"
            }
        }
    },
    "ConfiguredRenderEffectStage": {
        "type": "object",
        "required": ["effectId", "enabled", "parameters"],
        "properties": {
            "effectId": {
                "type": "string"
            },
            "enabled": {
                "type": "boolean"
            },
            "parameters": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/NamedValue"
                }
            }
        }
    },
    "SegmentState": {
        "type": "object",
        "required": ["segmentKey", "enabled", "renderMode", "paletteSource", "paletteParameters", "effectStages"],
        "properties": {
            "segmentKey": {
                "type": "string"
            },
            "enabled": {
                "type": "boolean"
            },
            "renderMode": {
                "type": "string",
                "enum": ["off", "effect", "external"]
            },
            "paletteSource": {
                "type": "string"
            },
            "paletteParameters": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/NamedValue"
                }
            },
            "effectStages": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/ConfiguredRenderEffectStage"
                }
            }
        }
    },
    "SegmentStateResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "segment"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "segment": {
                "$ref": "#/components/schemas/SegmentState"
            }
        }
    },
    "SegmentStatesResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "segments"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "segments": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/SegmentState"
                }
            }
        }
    },
    "SegmentsOverviewItem": {
        "type": "object",
        "required": ["segment", "active"],
        "properties": {
            "segment": {
                "$ref": "#/components/schemas/SegmentDefinition"
            },
            "active": {
                "type": "boolean"
            },
            "activeState": {
                "$ref": "#/components/schemas/SegmentState"
            }
        }
    },
    "SegmentsOverviewResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "segments"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "stateVersion": {
                "type": "integer",
                "minimum": 0
            },
            "segments": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/SegmentsOverviewItem"
                }
            }
        }
    },
    "OutputCapability": {
        "type": "object",
        "required": ["type", "description", "configSchema", "resourceHints"],
        "properties": {
            "type": {
                "type": "string"
            },
            "description": {
                "type": "string"
            },
            "configSchema": {
                "type": "object",
                "additionalProperties": true
            },
            "resourceHints": {
                "type": "array",
                "items": {
                    "type": "string"
                }
            }
        }
    },
    "OutputCapabilitiesResponse": {
        "type": "object",
        "required": ["schemaVersion", "capabilityVersion", "capabilities"],
        "properties": {
            "schemaVersion": {
                "type": "integer",
                "minimum": 1
            },
            "capabilityVersion": {
                "type": "integer",
                "minimum": 1
            },
            "capabilities": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/OutputCapability"
                }
            }
        }
    },
    "SegmentRenderModeRequest": {
        "type": "object",
        "required": ["renderMode"],
        "properties": {
            "renderMode": {
                "type": "string",
                "enum": ["off", "effect", "external"]
            }
        }
    },
    "SegmentEnabledRequest": {
        "type": "object",
        "required": ["enabled"],
        "properties": {
            "enabled": {
                "type": "boolean"
            }
        }
    },
    "SegmentPaletteRequest": {
        "type": "object",
        "required": ["paletteSource", "paletteParameters"],
        "properties": {
            "paletteSource": {
                "type": "string"
            },
            "paletteParameters": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/NamedValue"
                }
            }
        }
    },
    "SegmentDisplayRequest": {
        "type": "object",
        "required": ["colors"],
        "properties": {
            "colors": {
                "type": "string"
            }
        }
    },
    "SegmentEffectStagesRequest": {
        "type": "object",
        "required": ["effectStages"],
        "properties": {
            "effectStages": {
                "type": "array",
                "items": {
                    "$ref": "#/components/schemas/ConfiguredRenderEffectStage"
                }
            }
        }
    },
    "SegmentEffectStageRequest": {
        "type": "object",
        "required": ["effectStage"],
        "properties": {
            "effectStage": {
                "$ref": "#/components/schemas/ConfiguredRenderEffectStage"
            }
        }
    }
})json";

[[nodiscard]] std::string schemaRef(const std::string_view schemaName)
{
    return "#/components/schemas/" + std::string(schemaName);
}

[[nodiscard]] bool registerSchemas(IHttpOpenApiAccessor& accessor, const char* schemasJson)
{
    JsonDocument document;
    if (deserializeJson(document, schemasJson) != DeserializationError::Ok)
    {
        return false;
    }

    return accessor.registerComponent("schemas", document);
}

[[nodiscard]] JsonObject ensureObjectMember(JsonObject parent, const char* key)
{
    return parent[key].is<JsonObject>() ? parent[key].as<JsonObject>() : parent[key].to<JsonObject>();
}

} // namespace

void addJsonRequestBody(JsonObject operation, const std::string_view schemaName, const bool required)
{
    JsonObject requestBody = ensureObjectMember(operation, "requestBody");
    requestBody["required"] = required;

    JsonObject content = ensureObjectMember(requestBody, "content");
    JsonObject mediaType = ensureObjectMember(content, JsonContentType);
    JsonObject schema = ensureObjectMember(mediaType, "schema");
    schema["$ref"] = schemaRef(schemaName);
}

void addJsonResponse(JsonObject operation, const std::string_view statusCode, const std::string_view description,
                     const std::string_view schemaName)
{
    JsonObject responses = ensureObjectMember(operation, "responses");
    JsonObject response = ensureObjectMember(responses, std::string(statusCode).c_str());
    response["description"] = std::string(description);

    JsonObject content = ensureObjectMember(response, "content");
    JsonObject mediaType = ensureObjectMember(content, JsonContentType);
    JsonObject schema = ensureObjectMember(mediaType, "schema");
    schema["$ref"] = schemaRef(schemaName);
}

void addProblemResponse(JsonObject operation, const std::string_view statusCode, const std::string_view description)
{
    addJsonResponse(operation, statusCode, description, "ProblemResponse");
}

bool registerCommonSchemas(IHttpOpenApiAccessor& accessor)
{
    return registerSchemas(accessor, CommonSchemasJson);
}

bool registerCatalogSchemas(IHttpOpenApiAccessor& accessor)
{
    return registerSchemas(accessor, CatalogSchemasJson);
}

bool registerPresetSchemas(IHttpOpenApiAccessor& accessor)
{
    return registerSchemas(accessor, PresetSchemasJson);
}

bool registerSceneSchemas(IHttpOpenApiAccessor& accessor)
{
    return registerSchemas(accessor, SceneSchemasJson);
}

bool registerSystemSchemas(IHttpOpenApiAccessor& accessor)
{
    return registerSchemas(accessor, SystemSchemasJson);
}

bool registerRenderingSchemas(IHttpOpenApiAccessor& accessor)
{
    return registerSchemas(accessor, RenderingSchemasJson);
}

} // namespace PicoLED::HttpOpenApiSupport