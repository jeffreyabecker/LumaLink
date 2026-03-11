#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <vector>

#include "util/Json.h"

namespace PicoLED
{

struct SegmentRunConfig
{
    std::string outputKey;
    uint32_t physicalStart = 0;
    uint32_t physicalLength = 0;

    [[nodiscard]] static SegmentRunConfig fromJsonObject(const JsonObjectConst& json)
    {
        SegmentRunConfig config;
        config.outputKey = json["outputKey"] | "";
        config.physicalStart = json["physicalStart"] | 0U;
        config.physicalLength = json["physicalLength"] | 0U;
        return config;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["outputKey"] = outputKey.c_str();
        json["physicalStart"] = physicalStart;
        json["physicalLength"] = physicalLength;
    }
};

struct SegmentDefinitionConfig
{
    std::string title;
    std::string key;
    std::vector<SegmentRunConfig> runs;

    [[nodiscard]] static SegmentDefinitionConfig fromJsonObject(const JsonObjectConst& json)
    {
        SegmentDefinitionConfig config;
        config.title = json["title"] | "";
        config.key = json["key"] | "";

        JsonArrayConst runsJson = json["runs"].as<JsonArrayConst>();
        config.runs.reserve(runsJson.size());
        for (JsonVariantConst runValue : runsJson)
        {
            config.runs.push_back(SegmentRunConfig::fromJsonObject(runValue.as<JsonObjectConst>()));
        }

        return config;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["title"] = title.c_str();
        json["key"] = key.c_str();

        JsonArray runsJson = json["runs"].to<JsonArray>();
        for (const SegmentRunConfig& run : runs)
        {
            JsonObject runJson = runsJson.add<JsonObject>();
            run.writeJsonObject(runJson);
        }
    }
};

struct SegmentConfig
{
    static constexpr const char* JsonSchema = "./segments.schema.json";

    std::vector<SegmentDefinitionConfig> segments;

    [[nodiscard]] static SegmentConfig fromJsonObject(const JsonObjectConst& json)
    {
        SegmentConfig config;

        JsonArrayConst segmentsJson = json["segments"].as<JsonArrayConst>();
        config.segments.reserve(segmentsJson.size());
        for (JsonVariantConst segmentValue : segmentsJson)
        {
            config.segments.push_back(SegmentDefinitionConfig::fromJsonObject(segmentValue.as<JsonObjectConst>()));
        }

        return config;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["$schema"] = JsonSchema;

        JsonArray segmentsJson = json["segments"].to<JsonArray>();
        for (const SegmentDefinitionConfig& segment : segments)
        {
            JsonObject segmentJson = segmentsJson.add<JsonObject>();
            segment.writeJsonObject(segmentJson);
        }

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PicoLED