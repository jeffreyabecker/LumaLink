#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "config/PaletteConfig.h"
#include "render/BaseEffect.h"
#include "render/RenderStateTypes.h"
#include "util/Json.h"

namespace PicoLED
{

using RenderStateConfigParameterValue = Render::EffectParameterValue;

namespace Detail
{

[[nodiscard]] inline const char* renderStateParameterValueTypeName(const RenderStateConfigParameterValue& value)
{
    if (std::holds_alternative<int32_t>(value))
    {
        return "integer";
    }

    if (std::holds_alternative<float>(value))
    {
        return "float";
    }

    if (std::holds_alternative<bool>(value))
    {
        return "boolean";
    }

    return "string";
}

[[nodiscard]] inline RenderStateConfigParameterValue renderStateParameterValueFromJson(const JsonVariantConst& json,
                                                                                       std::string_view valueType)
{
    if (valueType == "boolean")
    {
        return json | false;
    }

    if (valueType == "string")
    {
        return std::string(json | "");
    }

    if (valueType == "float")
    {
        return static_cast<float>(json | 0.0f);
    }

    if (valueType == "integer")
    {
        return static_cast<int32_t>(json | 0);
    }

    if (json.is<bool>())
    {
        return json.as<bool>();
    }

    if (json.is<const char*>())
    {
        return std::string(json | "");
    }

    if (json.is<float>() || json.is<double>())
    {
        return static_cast<float>(json | 0.0f);
    }

    return static_cast<int32_t>(json | 0);
}

inline void writeRenderStateParameterValue(JsonObject& json, const char* key,
                                           const RenderStateConfigParameterValue& value)
{
    std::visit([&json, key](const auto& concreteValue) { json[key] = concreteValue; }, value);
}

} // namespace Detail

struct RenderEffectParameterConfig
{
    std::string id;
    RenderStateConfigParameterValue value = int32_t{0};

    [[nodiscard]] static RenderEffectParameterConfig fromJsonObject(const JsonObjectConst& json)
    {
        RenderEffectParameterConfig config;
        config.id = json["id"] | "";
        config.value =
            Detail::renderStateParameterValueFromJson(json["value"].as<JsonVariantConst>(), json["valueType"] | "");
        return config;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["id"] = id.c_str();
        json["valueType"] = Detail::renderStateParameterValueTypeName(value);
        Detail::writeRenderStateParameterValue(json, "value", value);
    }

    [[nodiscard]] bool operator==(const RenderEffectParameterConfig& other) const = default;
};

struct SegmentRenderStateConfig
{
    std::string segmentKey;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    PaletteSourceConfig paletteSource{};
    std::string effectId;
    std::vector<RenderEffectParameterConfig> effectParameters;
    std::string overlayId;
    std::vector<RenderEffectParameterConfig> overlayParameters;

    [[nodiscard]] static SegmentRenderStateConfig fromJsonObject(const JsonObjectConst& json)
    {
        SegmentRenderStateConfig config;
        config.segmentKey = json["segmentKey"] | "";
        SegmentRenderMode renderMode = SegmentRenderMode::Effect;
        if (!tryParseSegmentRenderMode(json["renderMode"] | "", renderMode))
        {
            renderMode = (json["enabled"] | true) ? SegmentRenderMode::Effect : SegmentRenderMode::Off;
        }
        config.renderMode = renderMode;
        config.paletteSource = PaletteSourceConfig::fromJsonObject(json["paletteSource"].as<JsonObjectConst>());
        config.effectId = json["effectId"] | "";

        JsonArrayConst parametersJson = json["effectParameters"].as<JsonArrayConst>();
        config.effectParameters.reserve(parametersJson.size());
        for (JsonVariantConst parameterValue : parametersJson)
        {
            config.effectParameters.push_back(
                RenderEffectParameterConfig::fromJsonObject(parameterValue.as<JsonObjectConst>()));
        }

        config.overlayId = json["overlayId"] | "";

        JsonArrayConst overlayParametersJson = json["overlayParameters"].as<JsonArrayConst>();
        config.overlayParameters.reserve(overlayParametersJson.size());
        for (JsonVariantConst parameterValue : overlayParametersJson)
        {
            config.overlayParameters.push_back(
                RenderEffectParameterConfig::fromJsonObject(parameterValue.as<JsonObjectConst>()));
        }

        return config;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["segmentKey"] = segmentKey.c_str();
        json["renderMode"] = toString(renderMode).data();
        JsonObject paletteSourceJson = json["paletteSource"].to<JsonObject>();
        paletteSource.writeJsonObject(paletteSourceJson);
        json["effectId"] = effectId.c_str();

        JsonArray parametersJson = json["effectParameters"].to<JsonArray>();
        for (const RenderEffectParameterConfig& parameter : effectParameters)
        {
            JsonObject parameterJson = parametersJson.add<JsonObject>();
            parameter.writeJsonObject(parameterJson);
        }

        json["overlayId"] = overlayId.c_str();
        JsonArray overlayParametersJson = json["overlayParameters"].to<JsonArray>();
        for (const RenderEffectParameterConfig& parameter : overlayParameters)
        {
            JsonObject parameterJson = overlayParametersJson.add<JsonObject>();
            parameter.writeJsonObject(parameterJson);
        }
    }

    [[nodiscard]] bool operator==(const SegmentRenderStateConfig& other) const
    {
        return segmentKey == other.segmentKey && renderMode == other.renderMode &&
               paletteSource == other.paletteSource && effectId == other.effectId &&
               effectParameters == other.effectParameters && overlayId == other.overlayId &&
               overlayParameters == other.overlayParameters;
    }
};

struct RenderStateConfig
{
    static constexpr const char* JsonSchema = "./render-state.schema.json";

    std::vector<SegmentRenderStateConfig> segments;

    [[nodiscard]] static RenderStateConfig fromJsonObject(const JsonObjectConst& json)
    {
        RenderStateConfig config;

        JsonArrayConst segmentsJson = json["segments"].as<JsonArrayConst>();
        config.segments.reserve(segmentsJson.size());
        for (JsonVariantConst segmentValue : segmentsJson)
        {
            config.segments.push_back(SegmentRenderStateConfig::fromJsonObject(segmentValue.as<JsonObjectConst>()));
        }

        return config;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["$schema"] = JsonSchema;

        JsonArray segmentsJson = json["segments"].to<JsonArray>();
        for (const SegmentRenderStateConfig& segment : segments)
        {
            JsonObject segmentJson = segmentsJson.add<JsonObject>();
            segment.writeJsonObject(segmentJson);
        }

        return json;
    }

    [[nodiscard]] bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PicoLED