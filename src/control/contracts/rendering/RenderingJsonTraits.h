#pragma once

#include <ArduinoJson.h>

#include <string_view>

#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/rendering/RenderingJsonCodecDetail.h"

namespace PicoLED
{

namespace RenderingManagerSerialization::Schema
{

using ControlJsonCodecSupport::StaticSchemaString;

static constexpr auto StripOutputConfigVariantSchema = StaticSchemaString{
    R"json({"type":"object","required":["id","en","tp","len","rev","inv","igm","gam","awl","ord","pcm","tim","idh","pio"],"properties":{"kd":{"type":"integer","enum":[0]},"id":{"type":"string"},"en":{"type":"boolean"},"tp":{"type":"string"},"len":{"type":"integer","minimum":0},"rev":{"type":"boolean"},"inv":{"type":"boolean"},"igm":{"type":"boolean"},"gam":{"type":"string"},"awl":{"type":"string"},"ord":{"type":"string"},"pcm":{"type":"string"},"tim":{"type":"object","required":["tah","tal","tbh","tbl","rst","cad"],"properties":{"tah":{"type":"integer","minimum":0},"tal":{"type":"integer","minimum":0},"tbh":{"type":"integer","minimum":0},"tbl":{"type":"integer","minimum":0},"rst":{"type":"integer","minimum":0},"cad":{"type":"integer","enum":[3,4]}}},"idh":{"type":"boolean"},"pin":{"type":"integer","minimum":0,"maximum":255},"pins":{"type":"array","minItems":2,"maxItems":2,"items":{"type":"integer","minimum":0,"maximum":255}},"pio":{"type":"integer","minimum":0,"maximum":255},"freq":{"type":"integer","minimum":0}}})json"};

static constexpr auto LightOutputConfigVariantSchema = StaticSchemaString{
    R"json({"type":"object","required":["id","en","drv","chan","px"],"properties":{"kd":{"type":"integer","enum":[1]},"id":{"type":"string"},"en":{"type":"boolean"},"drv":{"type":"string"},"prov":{"type":"string"},"chan":{"type":"object","properties":{"r":{"type":"integer","minimum":0,"maximum":255},"g":{"type":"integer","minimum":0,"maximum":255},"b":{"type":"integer","minimum":0,"maximum":255},"w":{"type":"integer","minimum":0,"maximum":255},"c":{"type":"integer","minimum":0,"maximum":255}},"additionalProperties":false},"px":{"type":"boolean"}}})json"};

static constexpr auto OutputConfigSchema = StaticSchemaString{R"json({"oneOf":[)json"} +
                                         StripOutputConfigVariantSchema +
                                         StaticSchemaString{R"json(,)json"} +
                                         LightOutputConfigVariantSchema +
                                         StaticSchemaString{R"json(]})json"};

static constexpr auto OutputsConfigSchema =
    StaticSchemaString{R"json({"type":"object","required":["outs"],"properties":{"outs":{"type":"array","items":)json"} +
    OutputConfigSchema + StaticSchemaString{R"json(}}})json"};

} // namespace RenderingManagerSerialization::Schema

template <> struct JsonContractTraits<SegmentConfig>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segs"],"properties":{"segs":{"type":"array","items":{"type":"object","required":["ttl","id","runs"],"properties":{"ttl":{"type":"string"},"id":{"type":"string"},"runs":{"type":"array","items":{"type":"object","required":["out","ps","pl"],"properties":{"out":{"type":"string"},"ps":{"type":"integer","minimum":0},"pl":{"type":"integer","minimum":0}}}}}}}}})json";

    [[nodiscard]] static SegmentConfig fromJsonObject(const JsonObjectConst& json)
    {
        SegmentConfig config;
        JsonArrayConst segmentsJson =
            json[RenderingManagerSerialization::Detail::SegmentJsonKeys::Segments].as<JsonArrayConst>();
        config.segments.reserve(segmentsJson.size());
        for (JsonVariantConst segmentValue : segmentsJson)
        {
            config.segments.push_back(RenderingManagerSerialization::Detail::parseSegmentDefinitionConfig(
                segmentValue.as<JsonObjectConst>()));
        }

        return config;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const SegmentConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonArray segmentsJson = json[RenderingManagerSerialization::Detail::SegmentJsonKeys::Segments].to<JsonArray>();
        for (const SegmentDefinitionConfig& segment : config.segments)
        {
            JsonObject segmentJson = segmentsJson.add<JsonObject>();
            RenderingManagerSerialization::Detail::writeSegmentDefinitionConfig(segmentJson, segment);
        }

        return document;
    }
};

template <> struct JsonContractTraits<OutputsConfig>
{
    static constexpr std::string_view JsonSchema = RenderingManagerSerialization::Schema::OutputsConfigSchema;

    [[nodiscard]] static OutputsConfig fromJsonObject(const JsonObjectConst& json)
    {
        OutputsConfig config;
        JsonArrayConst outputsJson =
            json[RenderingManagerSerialization::Detail::OutputJsonKeys::Outputs].as<JsonArrayConst>();
        config.outputs.reserve(outputsJson.size());
        for (JsonVariantConst outputValue : outputsJson)
        {
            config.outputs.push_back(
                RenderingManagerSerialization::Detail::parseOutputConfig(outputValue.as<JsonObjectConst>()));
        }

        return config;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const OutputsConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonArray outputsJson = json[RenderingManagerSerialization::Detail::OutputJsonKeys::Outputs].to<JsonArray>();
        for (const OutputConfig& output : config.outputs)
        {
            JsonObject outputJson = outputsJson.add<JsonObject>();
            RenderingManagerSerialization::Detail::writeOutputConfig(outputJson, output);
        }

        return document;
    }
};

template <> struct JsonContractTraits<RenderStateConfig>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segs"],"properties":{"segs":{"type":"array","items":{"type":"object","required":["seg","rm","pal","pp","stg"],"properties":{"seg":{"type":"string"},"rm":{"oneOf":[{"type":"integer","enum":[0,1,2]},{"type":"string","enum":["off","effect","external"]}]},"pal":{"oneOf":[{"type":"string"},{"type":"object","required":["stops"],"properties":{"stops":{"type":"string"}}},{"type":"object","required":["paletteId"],"properties":{"paletteId":{"type":"string"}}}]},"pp":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}},"stg":{"type":"array","items":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}}}}})json";

    [[nodiscard]] static RenderStateConfig fromJsonObject(const JsonObjectConst& json)
    {
        RenderStateConfig config;
        JsonArrayConst segmentsJson =
            json[RenderingManagerSerialization::Detail::RenderStateJsonKeys::Segments].as<JsonArrayConst>();
        config.segments.reserve(segmentsJson.size());
        for (JsonVariantConst segmentValue : segmentsJson)
        {
            config.segments.push_back(RenderingManagerSerialization::Detail::parseSegmentRenderStateConfig(
                segmentValue.as<JsonObjectConst>()));
        }

        return config;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderStateConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonArray segmentsJson =
            json[RenderingManagerSerialization::Detail::RenderStateJsonKeys::Segments].to<JsonArray>();
        for (const SegmentRenderStateConfig& segment : config.segments)
        {
            JsonObject segmentJson = segmentsJson.add<JsonObject>();
            RenderingManagerSerialization::Detail::writeSegmentRenderStateConfig(segmentJson, segment);
        }

        return document;
    }
};

} // namespace PicoLED
