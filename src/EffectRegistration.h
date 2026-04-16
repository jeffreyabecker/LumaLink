#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <type_traits>

#include <LumaLinkJson.h>

#include "IdSpec.h"
#include "render/BaseEffect.h"
#include "render/EffectParameterDescriptor.h"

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

struct EffectCatalogEntry
{
    std::string id{};
    std::string displayName{};
    std::string sourceModule{};
    std::string description{};
    std::string tags{};
    JsonDocument parameters{};
};

using EffectCatalogEntrySchemaSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", IdSpec>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"sourceModule", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"tags", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::any<>>>;

class EffectCatalogEntryCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state&)
    {
        static_assert(std::is_same_v<T, EffectCatalogEntry>, "EffectCatalogEntryCodec only supports EffectCatalogEntry");

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(json::error{.code = json::error_code::unexpected_type, .message = "expected object"});
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();
        EffectCatalogEntry entry;
        entry.id = std::string(object["id"] | "");
        entry.displayName = std::string(object["displayName"] | "");
        entry.sourceModule = std::string(object["sourceModule"] | "");
        entry.description = std::string(object["description"] | "");
        entry.tags = std::string(object["tags"] | "");
        entry.parameters.set(object["parameters"]);
        return entry;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state&)
    {
        static_assert(std::is_same_v<T, EffectCatalogEntry>, "EffectCatalogEntryCodec only supports EffectCatalogEntry");

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        object["id"] = value.id;
        object["displayName"] = value.displayName;
        object["sourceModule"] = value.sourceModule;
        object["description"] = value.description;
        object["tags"] = value.tags;

        const JsonVariantConst parameterSchema = value.parameters.template as<JsonVariantConst>();
        if (parameterSchema.isNull())
        {
            object["parameters"] = JsonObject();
        }
        else
        {
            object["parameters"].set(parameterSchema);
        }

        return {};
    }

    template <typename InnerSpec> static json::expected_void emit_schema(JsonVariant destination)
    {
        auto result = lumalink::json::generate_schema<InnerSpec>(destination);
        if (!result.has_value())
        {
            return result;
        }

        JsonObject schema = destination.to<JsonObject>();
        JsonObject properties = schema["properties"].to<JsonObject>();
        JsonObject parameterSchema = properties["parameters"].to<JsonObject>();
        parameterSchema["type"] = "object";
        parameterSchema["description"] = "JSON Schema document describing the effect parameter object.";
        return {};
    }
};

using EffectCatalogEntrySpec = lumalink::json::spec::with_codec<EffectCatalogEntrySchemaSpec, EffectCatalogEntryCodec>;
using EffectCatalogSpec = lumalink::json::spec::array_of<EffectCatalogEntrySpec>;

} // namespace lumalink::render

