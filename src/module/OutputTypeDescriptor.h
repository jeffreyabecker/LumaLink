#pragma once

#include <ArduinoJson.h>
#include <LumaLinkJson.h>

#include <any>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "IdSpec.h"
#include "colors/Color.h"
#include "core/IPixelBus.h"

namespace lumalink
{

struct OutputDefinitionVariant
{
    virtual ~OutputDefinitionVariant() = default;

     bool operator==(const OutputDefinitionVariant& other) const = default;
};

struct OutputDefinitionInfo
{
    std::optional<std::string> title = std::nullopt;
    bool enabled = false;
    uint32_t length = 0U;
    std::string type;
};

using OutputDefinitionInfoSpec =
    lumalink::json::spec::object<
        lumalink::json::spec::field<"title", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
                                 lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>,
                                 lumalink::json::spec::field<"length", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"type", lumalink::json::spec::string<>>>;

struct OutputDefinition
{
    std::string key;
    OutputDefinitionInfo info;
    std::any variant{};

    OutputDefinition() = default;

    template <typename TVariant>  const TVariant* tryAs() const
    {
        return std::any_cast<TVariant>(&variant);
    }
};

 inline std::string_view outputKey(const OutputDefinition& output)
{
    return output.key;
}

 inline std::string_view outputTitle(const OutputDefinition& output)
{
    return output.info.title.has_value() ? std::string_view(*output.info.title) : std::string_view{};
}

 inline uint32_t outputLength(const OutputDefinition& output)
{
    return output.info.length;
}

class OutputTypeDescriptor
{
  protected:
    std::string type_;
    std::string description_;

    explicit OutputTypeDescriptor(std::string type, std::string description)
        : type_(std::move(type)), description_(std::move(description))
    {
    }

  public:
    virtual ~OutputTypeDescriptor() = default;

     virtual std::string_view type() const { return type_; }
     virtual std::string_view description() const { return description_; }

     virtual json::expected<std::any> decode(const OutputDefinition& definition,
                                                          JsonObjectConst config) const = 0;
    virtual json::expected_void encode(const std::any& output, JsonVariant destination) const = 0;

     virtual json::expected_void emitSchema(JsonVariant destination) const = 0;

    virtual std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const = 0;
};

class IDescribeOutputTypes
{
  public:
    virtual ~IDescribeOutputTypes() = default;
     virtual std::vector<const OutputTypeDescriptor*> descriptors() const = 0;
};

class OutputDefinitionCodec;

using OutputDefinitionSchemaSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"key", IdSpec>,
    lumalink::json::spec::field<"info", OutputDefinitionInfoSpec>,
    lumalink::json::spec::field<"variant", lumalink::json::spec::any<>>>;

using OutputDefinitionSpec = lumalink::json::spec::with_codec<OutputDefinitionSchemaSpec, OutputDefinitionCodec>;
class OutputDefinitionCodec
{
  public:
    static void bindOutputTypes(const IDescribeOutputTypes* outputTypes) { describedOutputTypes_ = outputTypes; }

     static const IDescribeOutputTypes* describedOutputTypes() { return describedOutputTypes_; }

    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state& state)
    {
        static_assert(std::is_same_v<T, OutputDefinition>, "OutputDefinitionCodec only supports OutputDefinition");

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::unexpected_type, state.context,
                                                                       "expected object"));
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();
        OutputDefinition output;

        output.key = std::string(object["key"] | "");
        if (!isValidIdPattern(output.key))
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed,
                                                                       state.context,
                                                                       "output key must use the shared id format"));
        }

        const auto decodedInfo = lumalink::json::deserialize<OutputDefinitionInfo, OutputDefinitionInfoSpec>(
            JsonVariantConst(object["info"]));
        if (!decodedInfo.has_value())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed,
                                                                       state.context, decodedInfo.error().message));
        }

        output.info = decodedInfo.value();

        if (const OutputTypeDescriptor* descriptor = findDescriptor(output.info.type); descriptor != nullptr)
        {
            auto decoded = descriptor->decode(output, object);
            if (decoded.has_value())
            {
                output.variant = std::move(decoded.value());
                return output;
            }

            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed,
                                                                       state.context, decoded.error().message));
        }

        return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed, state.context,
                                                                   "no output descriptor is registered for this type"));
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state& state)
    {
        static_assert(std::is_same_v<T, OutputDefinition>, "OutputDefinitionCodec only supports OutputDefinition");

        const OutputTypeDescriptor* descriptor = findDescriptor(value.info.type);
        if (descriptor == nullptr)
        {
            return std::unexpected(
                json::detail::make_error<InnerSpec>(json::error_code::validation_failed, state.context,
                                                    "no output descriptor is registered for this type"));
        }

        const auto encoded = descriptor->encode(value.variant, destination);
        if (!encoded.has_value())
        {
            return encoded;
        }

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        if (!isValidIdPattern(value.key))
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed,
                                                                       state.context,
                                                                       "output key must use the shared id format"));
        }
        object["key"] = value.key;

        JsonObject infoObject = object["info"].to<JsonObject>();
        auto inforResult = lumalink::json::serialize<OutputDefinitionInfoSpec>(value.info, infoObject);
        if (!inforResult.has_value())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed,
                                                                       state.context, inforResult.error().message));
        }
        return {};
    }


    template <typename InnerSpec> static json::expected_void emit_schema(JsonVariant destination)
    {
        if (describedOutputTypes_ == nullptr || describedOutputTypes_->descriptors().empty())
        {
            return std::unexpected(
                json::detail::make_error<InnerSpec>(json::error_code::validation_failed, {}, "no output type descriptors are registered"));
        }
                
        JsonObject schema = destination.to<JsonObject>();
        schema["type"] = "object";

        JsonObject properties = schema["properties"].to<JsonObject>();
        properties["key"] = JsonObject();
        properties["key"]["type"] = "string";
        properties["key"]["description"] = "Unique key for this output definition";
        properties["info"] = JsonObject();
        auto infoResult = lumalink::json::generate_schema<OutputDefinitionInfoSpec>(properties["info"]);
        if(!infoResult.has_value())
        {
            return infoResult;
        }
        properties["info"]["properties"]["type"]["description"] = "Type discriminator for the output definition. Must match one of the registered output type descriptors.";
        JsonObject variantSchema = properties["variant"].to<JsonObject>();
        JsonArray oneOf = variantSchema["oneOf"].to<JsonArray>();
        for (const OutputTypeDescriptor* descriptor : describedOutputTypes_->descriptors())
        {
            if (descriptor == nullptr)
            {
                continue;
            }
            JsonVariant branch = oneOf.add<JsonVariant>();
            const auto emitted = descriptor->emitSchema(branch);
            if (!emitted.has_value())
            {
                return emitted;
            }
        }        

        JsonArray typeEnum = properties["info"]["properties"]["type"]["enum"].to<JsonArray>();
        for (const OutputTypeDescriptor* descriptor : describedOutputTypes_->descriptors())
        {
            if (descriptor == nullptr)
            {
                continue;
            }

            typeEnum.add(descriptor->type().data());
        }

        JsonArray required = schema["required"].to<JsonArray>();
        required.add("key");
        required.add("info");
        required.add("variant");

        return {};
    }

  private:
     static const OutputTypeDescriptor* findDescriptor(const std::string_view discriminator)
    {
        if (describedOutputTypes_ == nullptr || discriminator.empty())
        {
            return nullptr;
        }

        for (const OutputTypeDescriptor* descriptor : describedOutputTypes_->descriptors())
        {
            if (descriptor != nullptr && descriptor->type() == discriminator)
            {
                return descriptor;
            }
        }

        return nullptr;
    }

    inline static const IDescribeOutputTypes* describedOutputTypes_ = nullptr;
};

} // namespace lumalink
