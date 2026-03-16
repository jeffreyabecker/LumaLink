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

struct SegmentRenderStateReadModel
{
    static constexpr std::string_view JsonSchema = Schema::SegmentRenderStateReadModelSchema;

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SegmentRenderStateConfig segment;

    [[nodiscard]] static SegmentRenderStateReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SegmentRenderStateReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1U;
        model.stateVersion = json["stateVersion"] | 0U;
        model.segment =
            RenderingManagerSerialization::Detail::parseSegmentRenderStateConfig(json["segment"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        JsonObject segmentJson = json["segment"].to<JsonObject>();
        RenderingManagerSerialization::Detail::writeSegmentRenderStateConfig(segmentJson, segment);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace RenderingControl

} // namespace PicoLED