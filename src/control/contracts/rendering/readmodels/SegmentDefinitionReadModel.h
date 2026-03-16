#pragma once

#include <cstdint>
#include <string_view>

#include "config/RenderingConfigs.h"
#include "control/contracts/rendering/RenderingJsonCodecDetail.h"
#include "control/contracts/rendering/schema/ReadModelSchemas.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct SegmentDefinitionReadModel
{
    static constexpr std::string_view JsonSchema = Schema::SegmentDefinitionReadModelSchema;

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SegmentDefinitionConfig segment;

    [[nodiscard]] static SegmentDefinitionReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SegmentDefinitionReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1U;
        model.stateVersion = json["stateVersion"] | 0U;
        model.segment =
            RenderingManagerSerialization::Detail::parseSegmentDefinitionConfig(json["segment"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        JsonObject segmentJson = json["segment"].to<JsonObject>();
        RenderingManagerSerialization::Detail::writeSegmentDefinitionConfig(segmentJson, segment);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace RenderingControl

} // namespace PicoLED