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

struct RenderEffectStageConfig
{
    std::string effectId;
    std::vector<RenderEffectParameterConfig> parameters;
    bool enabled = true;

    [[nodiscard]] static RenderEffectStageConfig fromJsonObject(const JsonObjectConst& json)
    {
        RenderEffectStageConfig config;
        config.effectId = json["effectId"] | "";
        config.enabled = json["enabled"].isNull() ? true : static_cast<bool>(json["enabled"] | true);

        JsonArrayConst parametersJson = json["parameters"].as<JsonArrayConst>();
        config.parameters.reserve(parametersJson.size());
        for (JsonVariantConst parameterValue : parametersJson)
        {
            config.parameters.push_back(
                RenderEffectParameterConfig::fromJsonObject(parameterValue.as<JsonObjectConst>()));
        }

        return config;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["effectId"] = effectId.c_str();
        json["enabled"] = enabled;

        JsonArray parametersJson = json["parameters"].to<JsonArray>();
        for (const RenderEffectParameterConfig& parameter : parameters)
        {
            JsonObject parameterJson = parametersJson.add<JsonObject>();
            parameter.writeJsonObject(parameterJson);
        }
    }

    [[nodiscard]] bool operator==(const RenderEffectStageConfig& other) const = default;
};

struct SegmentRenderStateConfig
{
    std::string segmentKey;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    PaletteSourceConfig paletteSource{};
    std::vector<RenderEffectStageConfig> effectStages;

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
        if (json["effectStages"].is<JsonArrayConst>())
        {
            JsonArrayConst stagesJson = json["effectStages"].as<JsonArrayConst>();
            config.effectStages.reserve(stagesJson.size());
            for (JsonVariantConst stageValue : stagesJson)
            {
                config.effectStages.push_back(
                    RenderEffectStageConfig::fromJsonObject(stageValue.as<JsonObjectConst>()));
            }
        }
        else
        {
            RenderEffectStageConfig baseStage;
            baseStage.effectId = json["effectId"] | "";
            JsonArrayConst parametersJson = json["effectParameters"].as<JsonArrayConst>();
            baseStage.parameters.reserve(parametersJson.size());
            for (JsonVariantConst parameterValue : parametersJson)
            {
                baseStage.parameters.push_back(
                    RenderEffectParameterConfig::fromJsonObject(parameterValue.as<JsonObjectConst>()));
            }

            if (!baseStage.effectId.empty() || !baseStage.parameters.empty())
            {
                config.effectStages.push_back(std::move(baseStage));
            }

            RenderEffectStageConfig overlayStage;
            overlayStage.effectId = json["overlayId"] | "";
            JsonArrayConst overlayParametersJson = json["overlayParameters"].as<JsonArrayConst>();
            overlayStage.parameters.reserve(overlayParametersJson.size());
            for (JsonVariantConst parameterValue : overlayParametersJson)
            {
                overlayStage.parameters.push_back(
                    RenderEffectParameterConfig::fromJsonObject(parameterValue.as<JsonObjectConst>()));
            }

            if (!overlayStage.effectId.empty() || !overlayStage.parameters.empty())
            {
                config.effectStages.push_back(std::move(overlayStage));
            }
        }

        return config;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["segmentKey"] = segmentKey.c_str();
        json["renderMode"] = toString(renderMode).data();
        JsonObject paletteSourceJson = json["paletteSource"].to<JsonObject>();
        paletteSource.writeJsonObject(paletteSourceJson);
        JsonArray effectStagesJson = json["effectStages"].to<JsonArray>();
        for (const RenderEffectStageConfig& effectStage : effectStages)
        {
            JsonObject effectStageJson = effectStagesJson.add<JsonObject>();
            effectStage.writeJsonObject(effectStageJson);
        }
    }

    [[nodiscard]] bool operator==(const SegmentRenderStateConfig& other) const
    {
        return segmentKey == other.segmentKey && renderMode == other.renderMode &&
               paletteSource == other.paletteSource && effectStages == other.effectStages;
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