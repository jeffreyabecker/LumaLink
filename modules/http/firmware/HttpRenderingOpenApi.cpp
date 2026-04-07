#include "modules/http/firmware/HttpRenderingOpenApi.h"

#include "modules/http/firmware/HttpOpenApiSupport.h"

namespace lumalink
{

namespace
{

constexpr const char* RenderingSchemasJson = R"json({
    "OutputConfig": {
        "type": "object",
        "additionalProperties": true
    },
    "OutputDefinition": {
        "type": "object",
        "required": ["outputKey", "title", "type", "length", "config"],
        "properties": {
            "outputKey": { "type": "string" },
            "title": { "type": "string" },
            "type": { "type": "string" },
            "length": { "type": "integer", "minimum": 1 },
            "config": { "$ref": "#/components/schemas/OutputConfig" }
        }
    },
    "OutputDefinitionRequest": {
        "type": "object",
        "required": ["output"],
        "properties": {
            "output": { "$ref": "#/components/schemas/OutputDefinition" }
        }
    },
    "OutputsResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "outputs"],
        "properties": {
            "schemaVersion": { "type": "integer", "minimum": 1 },
            "stateVersion": { "type": "integer", "minimum": 0 },
            "outputs": { "type": "array", "items": { "$ref": "#/components/schemas/OutputDefinition" } }
        }
    },
    "OutputResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "output"],
        "properties": {
            "schemaVersion": { "type": "integer", "minimum": 1 },
            "stateVersion": { "type": "integer", "minimum": 0 },
            "output": { "$ref": "#/components/schemas/OutputDefinition" }
        }
    },
    "SegmentRun": {
        "type": "object",
        "required": ["outputKey", "pixelStart", "pixelLength"],
        "properties": {
            "outputKey": { "type": "string" },
            "pixelStart": { "type": "integer", "minimum": 0 },
            "pixelLength": { "type": "integer", "minimum": 1 }
        }
    },
    "SegmentDefinition": {
        "type": "object",
        "required": ["segmentKey", "title", "runs"],
        "properties": {
            "segmentKey": { "type": "string" },
            "title": { "type": "string" },
            "curated": { "type": "boolean" },
            "runs": { "type": "array", "items": { "$ref": "#/components/schemas/SegmentRun" } }
        }
    },
    "SegmentDefinitionRequest": {
        "type": "object",
        "required": ["segment"],
        "properties": {
            "segment": { "$ref": "#/components/schemas/SegmentDefinition" }
        }
    },
    "SegmentDefinitionResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "segment"],
        "properties": {
            "schemaVersion": { "type": "integer", "minimum": 1 },
            "stateVersion": { "type": "integer", "minimum": 0 },
            "segment": { "$ref": "#/components/schemas/SegmentDefinition" }
        }
    },
    "ConfiguredRenderEffectStage": {
        "type": "object",
        "required": ["effectId", "enabled", "parameters"],
        "properties": {
            "effectId": { "type": "string" },
            "enabled": { "type": "boolean" },
            "parameters": { "type": "array", "items": { "$ref": "#/components/schemas/NamedValue" } }
        }
    },
    "SegmentState": {
        "type": "object",
        "required": ["segmentKey", "enabled", "renderMode", "paletteSource", "paletteParameters", "effectStages"],
        "properties": {
            "segmentKey": { "type": "string" },
            "enabled": { "type": "boolean" },
            "renderMode": { "type": "string", "enum": ["off", "effect", "external"] },
            "paletteSource": { "type": "string" },
            "paletteParameters": { "type": "array", "items": { "$ref": "#/components/schemas/NamedValue" } },
            "effectStages": { "type": "array", "items": { "$ref": "#/components/schemas/ConfiguredRenderEffectStage" } }
        }
    },
    "SegmentStateResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "segment"],
        "properties": {
            "schemaVersion": { "type": "integer", "minimum": 1 },
            "stateVersion": { "type": "integer", "minimum": 0 },
            "segment": { "$ref": "#/components/schemas/SegmentState" }
        }
    },
    "SegmentStatesResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "segments"],
        "properties": {
            "schemaVersion": { "type": "integer", "minimum": 1 },
            "stateVersion": { "type": "integer", "minimum": 0 },
            "segments": { "type": "array", "items": { "$ref": "#/components/schemas/SegmentState" } }
        }
    },
    "SegmentsOverviewItem": {
        "type": "object",
        "required": ["segment", "active"],
        "properties": {
            "segment": { "$ref": "#/components/schemas/SegmentDefinition" },
            "active": { "type": "boolean" },
            "activeState": { "$ref": "#/components/schemas/SegmentState" }
        }
    },
    "SegmentsOverviewResponse": {
        "type": "object",
        "required": ["schemaVersion", "stateVersion", "segments"],
        "properties": {
            "schemaVersion": { "type": "integer", "minimum": 1 },
            "stateVersion": { "type": "integer", "minimum": 0 },
            "segments": { "type": "array", "items": { "$ref": "#/components/schemas/SegmentsOverviewItem" } }
        }
    },
    "OutputCapability": {
        "type": "object",
        "required": ["type", "description", "configSchema", "resourceHints"],
        "properties": {
            "type": { "type": "string" },
            "description": { "type": "string" },
            "configSchema": { "type": "object", "additionalProperties": true },
            "resourceHints": { "type": "array", "items": { "type": "string" } }
        }
    },
    "OutputCapabilitiesResponse": {
        "type": "object",
        "required": ["schemaVersion", "capabilityVersion", "capabilities"],
        "properties": {
            "schemaVersion": { "type": "integer", "minimum": 1 },
            "capabilityVersion": { "type": "integer", "minimum": 1 },
            "capabilities": { "type": "array", "items": { "$ref": "#/components/schemas/OutputCapability" } }
        }
    },
    "SegmentRenderModeRequest": {
        "type": "object",
        "required": ["renderMode"],
        "properties": {
            "renderMode": { "type": "string", "enum": ["off", "effect", "external"] }
        }
    },
    "SegmentEnabledRequest": {
        "type": "object",
        "required": ["enabled"],
        "properties": {
            "enabled": { "type": "boolean" }
        }
    },
    "SegmentPaletteRequest": {
        "type": "object",
        "required": ["paletteSource", "paletteParameters"],
        "properties": {
            "paletteSource": { "type": "string" },
            "paletteParameters": { "type": "array", "items": { "$ref": "#/components/schemas/NamedValue" } }
        }
    },
    "SegmentDisplayRequest": {
        "type": "object",
        "required": ["colors"],
        "properties": {
            "colors": { "type": "string" }
        }
    },
    "SegmentEffectStagesRequest": {
        "type": "object",
        "required": ["effectStages"],
        "properties": {
            "effectStages": { "type": "array", "items": { "$ref": "#/components/schemas/ConfiguredRenderEffectStage" } }
        }
    },
    "SegmentEffectStageRequest": {
        "type": "object",
        "required": ["effectStage"],
        "properties": {
            "effectStage": { "$ref": "#/components/schemas/ConfiguredRenderEffectStage" }
        }
    }
})json";

} // namespace

bool registerRenderingOpenApiSchemas(IHttpOpenApiAccessor& accessor)
{
    return http_openapi_support::registerSchemaComponents(accessor, RenderingSchemasJson);
}

} // namespace lumalink