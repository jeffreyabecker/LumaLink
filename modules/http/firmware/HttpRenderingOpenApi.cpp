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
    "OutputDefinitionList": {
        "type": "array",
        "items": { "$ref": "#/components/schemas/OutputDefinition" }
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
    "SegmentsOverviewItem": {
        "type": "object",
        "required": ["segment", "active"],
        "properties": {
            "segment": { "$ref": "#/components/schemas/SegmentDefinition" },
            "active": { "type": "boolean" }
        }
    },
    "SegmentsOverview": {
        "type": "array",
        "items": { "$ref": "#/components/schemas/SegmentsOverviewItem" }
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
    "OutputCapabilities": {
        "type": "array",
        "items": { "$ref": "#/components/schemas/OutputCapability" }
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
    }
})json";

} // namespace

bool registerRenderingOpenApiSchemas(IHttpOpenApiAccessor& accessor)
{
    return http_openapi_support::registerSchemaComponents(accessor, RenderingSchemasJson);
}

} // namespace lumalink