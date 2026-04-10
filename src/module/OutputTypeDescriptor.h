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

#include "colors/Color.h"
#include "core/IPixelBus.h"
#include "util/DispatchError.h"

namespace lumalink
{

struct OutputDefinitionVariant
{
        virtual ~OutputDefinitionVariant() = default;

        [[nodiscard]] bool operator==(const OutputDefinitionVariant& other) const = default;
};

struct OutputDefinition
{
        std::string key;
        std::optional<std::string> title = std::nullopt;
        std::optional<bool> enabled = std::nullopt;
        std::optional<uint32_t> length = std::nullopt;
        std::string type;
        std::any variant{};

        OutputDefinition() = default;

        template <typename TVariant> [[nodiscard]] const TVariant* tryAs() const
        {
                return std::any_cast<TVariant>(&variant);
        }
};

    [[nodiscard]] inline std::string_view outputKey(const OutputDefinition& output)
    {
        return output.key;
    }

    [[nodiscard]] inline std::string_view outputTitle(const OutputDefinition& output)
    {
        return output.title.has_value() ? std::string_view(*output.title) : std::string_view{};
    }

    [[nodiscard]] inline uint32_t outputLength(const OutputDefinition& output)
    {
        return output.length.value_or(0U);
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

        [[nodiscard]] virtual std::string_view type() const { return type_; }
        [[nodiscard]] virtual std::string_view description() const { return description_; }

        [[nodiscard]] virtual json::expected<std::any> decode(const OutputDefinition& definition,
                                                                                                                    JsonObjectConst config) const = 0;
        virtual json::expected_void encode(const std::any& output, JsonVariant destination) const = 0;

        [[nodiscard]] virtual json::expected_void emitSchema(JsonVariant destination) const = 0;

        virtual std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const = 0;
};

class IDescribeOutputTypes
{
    public:
        virtual ~IDescribeOutputTypes() = default;
        [[nodiscard]] virtual std::vector<const OutputTypeDescriptor*> descriptors() const = 0;
};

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
            auto decoded = descriptor->decode(output, object);
            if (decoded.has_value())
            {
                output.variant = std::move(decoded.value());
                return output;
            }

            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed,
                                                                       state.context, decoded.error().message));
        }

        return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed,
                                                                   state.context,
                                                                   "no output descriptor is registered for this type"));
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state& state)
    {
        static_assert(std::is_same_v<T, OutputDefinition>, "OutputDefinitionCodec only supports OutputDefinition");

        const OutputTypeDescriptor* descriptor = findDescriptor(value.type);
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

        if (!value.type.empty())
        {
            object["type"] = value.type;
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
