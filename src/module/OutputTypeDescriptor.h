#pragma once

#include <ArduinoJson.h>
#include <LumaLinkJson.h>

#include <any>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "colors/Color.h"
#include "core/IPixelBus.h"
#include "util/DispatchError.h"

namespace lumalink
{

class OutputDefinitionCodec;

using OutputDefinitionSpec = lumalink::json::spec::with_codec<lumalink::json::spec::any<>, OutputDefinitionCodec>;
class OutputDefinitionCodec
{
  public:
    static void bindOutputTypes(const IDescribeOutputTypes* outputTypes) { describedOutputTypes_ = outputTypes; }

    [[nodiscard]] static const IDescribeOutputTypes* describedOutputTypes() { return describedOutputTypes_; }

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
        const JsonVariantConst titleValue = object["title"];
        if (!titleValue.isUnbound() && !titleValue.isNull())
        {
            output.title = std::string(titleValue | "");
        }

        const JsonVariantConst enabledValue = object["enabled"];
        if (!enabledValue.isUnbound() && !enabledValue.isNull())
        {
            output.enabled = enabledValue | false;
        }

        const JsonVariantConst lengthValue = object["length"];
        if (!lengthValue.isUnbound() && !lengthValue.isNull())
        {
            output.length = static_cast<uint32_t>(lengthValue | 0U);
        }

        const std::string_view driver = object["driver"] | "";
        if (!driver.empty())
        {
            output.type = std::string(driver);
        }
        else
        {
            const std::string_view type = object["type"] | "";
            output.type = std::string(type);
        }

        if (const OutputTypeDescriptor* descriptor = findDescriptor(output.type); descriptor != nullptr)
        {
            auto decoded = descriptor->decode(object);
            if (decoded.has_value())
            {
                return decoded.value();
            }

            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed,
                                                                       state.context, decoded.error().message));
        }

        JsonDocument document;
        document.set(object);
        output.variant = UnknownOutputDefinitionVariant(std::move(document));
        return output;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state& state)
    {
        static_assert(std::is_same_v<T, OutputDefinition>, "OutputDefinitionCodec only supports OutputDefinition");

        if (const auto* unknown = value.template tryAs<UnknownOutputDefinitionVariant>())
        {
            destination.set(unknown->document.template as<JsonVariantConst>());
            return {};
        }

        const OutputTypeDescriptor* descriptor = findDescriptor(value.discriminator);
        if (descriptor == nullptr)
        {
            return std::unexpected(
                json::detail::make_error<InnerSpec>(json::error_code::validation_failed, state.context,
                                                    "no output descriptor is registered for this type"));
        }

        const auto encoded = descriptor->encode(value, destination);
        if (!encoded.has_value())
        {
            return encoded;
        }

        JsonObject object = destination.to<JsonObject>();
        object["key"] = value.key;

        if (value.title.has_value())
        {
            object["title"] = *value.title;
        }

        if (value.enabled.has_value())
        {
            object["enabled"] = *value.enabled;
        }

        if (value.length.has_value())
        {
            object["length"] = *value.length;
        }

        if (!value.discriminator.empty())
        {
            object["type"] = value.discriminator;
        }

        return {};
    }

    template <typename InnerSpec> static json::expected_void emit_schema(JsonVariant destination)
    {
        JsonObject schema = destination.to<JsonObject>();
        JsonArray oneOf = schema["oneOf"].to<JsonArray>();

        if (describedOutputTypes_ == nullptr)
        {
            JsonObject generic = oneOf.add<JsonObject>();
            generic["type"] = "object";
            return {};
        }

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

        return {};
    }

  private:
    [[nodiscard]] static const OutputTypeDescriptor* findDescriptor(const std::string_view discriminator)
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
