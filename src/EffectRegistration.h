#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include <LumaLinkJson.h>

#include "render/BaseEffect.h"

namespace lumalink::render
{

using EffectId = std::string;
using EffectInstanceFactory = std::function<BaseEffectPtr()>;
using EffectSchemaFactory = std::function<JsonDocument()>;

enum class EffectStageKind : uint8_t
{
    Source,
    Filter,
};

inline JsonDocument makeEmptyEffectParameterSchema()
{
    JsonDocument schema;
    JsonObject root = schema.to<JsonObject>();
    root["type"] = "object";
    root["additionalProperties"] = false;
    return schema;
}

template <typename TSpec> JsonDocument generateEffectParameterSchemaDocument()
{
    JsonDocument schema;
    const auto result = lumalink::json::generate_schema<TSpec>(schema);
    if (!result.has_value())
    {
        return makeEmptyEffectParameterSchema();
    }

    return schema;
}
struct EffectRegistration
{
    EffectId id{};
    std::string displayName{};
    std::string sourceModule{};
    std::string description{};
    std::string tags{};
    EffectStageKind stageKind = EffectStageKind::Source;
    EffectSchemaFactory getJsonSchema{};
    EffectInstanceFactory factory{};

    bool isValid() const
    {
        if (id.empty() || displayName.empty() || sourceModule.empty() || !static_cast<bool>(getJsonSchema) ||
            !static_cast<bool>(factory))
        {
            return false;
        }

        JsonDocument schema = getJsonSchema();
        return schema.as<JsonVariantConst>().is<JsonObjectConst>();
    }

    BaseEffectPtr createInstance() const
    {
        if (!factory)
        {
            return {};
        }

        return factory();
    }
};

} // namespace lumalink::render

