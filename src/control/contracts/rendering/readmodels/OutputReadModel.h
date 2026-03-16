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

struct OutputReadModel
{
    static constexpr std::string_view JsonSchema = Schema::OutputReadModelSchema;

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    OutputConfig output;

    [[nodiscard]] static OutputReadModel fromJsonObject(const JsonObjectConst& json)
    {
        OutputReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1U;
        model.stateVersion = json["stateVersion"] | 0U;
        model.output = RenderingManagerSerialization::Detail::parseOutputConfig(json["output"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        JsonObject outputJson = json["output"].to<JsonObject>();
        RenderingManagerSerialization::Detail::writeOutputConfig(outputJson, output);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace RenderingControl

} // namespace PicoLED