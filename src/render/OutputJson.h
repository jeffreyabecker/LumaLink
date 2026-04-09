#pragma once

#include <optional>
#include <string_view>

#include "config/RenderingConfigs.h"
#include "render/RenderingJsonSupport.h"

namespace lumalink
{

namespace output_json
{

using OutputTimingSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"tah", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tal", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbh", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbl", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"rst", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"cad", lumalink::json::spec::integer<>>>;

using OutputChannelPinsSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"r", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"g", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"b", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"w", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"c", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

using OutputDefinitionSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"ttl", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"tp", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"drv", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"len", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"rev", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"inv", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"igm", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"gam", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"awl", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"ord", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"pcm", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"tim", lumalink::json::spec::optional<OutputTimingSpec>>,
    lumalink::json::spec::field<"idh", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"pin", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<
        "pins", lumalink::json::spec::optional<lumalink::json::spec::array_of<lumalink::json::spec::integer<>>>>,
    lumalink::json::spec::field<"pio", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"freq", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"prov", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"chan", lumalink::json::spec::optional<OutputChannelPinsSpec>>,
    lumalink::json::spec::field<"px", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>>;

namespace detail
{

[[nodiscard]] inline std::optional<std::string> optionalString(const JsonObjectConst source, const char* key)
{
    const JsonVariantConst value = source[key];
    if (value.isUnbound() || value.isNull())
    {
        return std::nullopt;
    }

    return std::string(value | "");
}

[[nodiscard]] inline std::optional<bool> optionalBool(const JsonObjectConst source, const char* key)
{
    const JsonVariantConst value = source[key];
    if (value.isUnbound() || value.isNull())
    {
        return std::nullopt;
    }

    return value | false;
}

template <typename T>
[[nodiscard]] inline std::optional<T> optionalUnsigned(const JsonObjectConst source, const char* key)
{
    const JsonVariantConst value = source[key];
    if (value.isUnbound() || value.isNull())
    {
        return std::nullopt;
    }

    return static_cast<T>(value | 0U);
}

template <typename T>
inline void writeOptional(JsonObject destination, const char* key, const std::optional<T>& value)
{
    if (value.has_value())
    {
        destination[key] = *value;
    }
}

[[nodiscard]] inline std::optional<OutputTimingDocument> decodeTiming(const JsonObjectConst source)
{
    const JsonObjectConst timing = source[rendering_json::Detail::OutputJsonKeys::Timing].as<JsonObjectConst>();
    if (timing.isNull())
    {
        return std::nullopt;
    }

    OutputTimingDocument document;
    document.t0hNs = optionalUnsigned<uint32_t>(timing, rendering_json::Detail::OutputJsonKeys::T0hNs);
    document.t0lNs = optionalUnsigned<uint32_t>(timing, rendering_json::Detail::OutputJsonKeys::T0lNs);
    document.t1hNs = optionalUnsigned<uint32_t>(timing, rendering_json::Detail::OutputJsonKeys::T1hNs);
    document.t1lNs = optionalUnsigned<uint32_t>(timing, rendering_json::Detail::OutputJsonKeys::T1lNs);
    document.resetNs = optionalUnsigned<uint32_t>(timing, rendering_json::Detail::OutputJsonKeys::ResetNs);
    document.cadence = optionalUnsigned<uint8_t>(timing, rendering_json::Detail::OutputJsonKeys::Cadence);
    return document;
}

[[nodiscard]] inline std::optional<OutputChannelPinsDocument> decodeChannelPins(const JsonObjectConst source)
{
    const JsonObjectConst channelPins = source[rendering_json::Detail::OutputJsonKeys::ChannelPins].as<JsonObjectConst>();
    if (channelPins.isNull())
    {
        return std::nullopt;
    }

    OutputChannelPinsDocument document;
    const auto readChannel = [&channelPins](const char* key) -> std::optional<int32_t>
    {
        const JsonVariantConst value = channelPins[key];
        if (value.isUnbound() || value.isNull())
        {
            return std::nullopt;
        }

        return static_cast<int32_t>(value | 0);
    };

    document.r = readChannel("r");
    document.g = readChannel("g");
    document.b = readChannel("b");
    document.w = readChannel("w");
    document.c = readChannel("c");
    return document;
}

inline void encodeTiming(const OutputTimingDocument& timing, JsonObject destination)
{
    writeOptional(destination, rendering_json::Detail::OutputJsonKeys::T0hNs, timing.t0hNs);
    writeOptional(destination, rendering_json::Detail::OutputJsonKeys::T0lNs, timing.t0lNs);
    writeOptional(destination, rendering_json::Detail::OutputJsonKeys::T1hNs, timing.t1hNs);
    writeOptional(destination, rendering_json::Detail::OutputJsonKeys::T1lNs, timing.t1lNs);
    writeOptional(destination, rendering_json::Detail::OutputJsonKeys::ResetNs, timing.resetNs);
    writeOptional(destination, rendering_json::Detail::OutputJsonKeys::Cadence, timing.cadence);
}

inline void encodeChannelPins(const OutputChannelPinsDocument& channelPins, JsonObject destination)
{
    writeOptional(destination, "r", channelPins.r);
    writeOptional(destination, "g", channelPins.g);
    writeOptional(destination, "b", channelPins.b);
    writeOptional(destination, "w", channelPins.w);
    writeOptional(destination, "c", channelPins.c);
}

} // namespace detail

} // namespace output_json

[[nodiscard]] inline JsonDocument cloneJsonObject(const JsonObjectConst source)
{
    JsonDocument document;
    document.set(source);
    return document;
}

[[nodiscard]] inline JsonDocument cloneOutputDocument(const OutputDefinition& output)
{
    JsonDocument document;
    const auto encoded = lumalink::json::serialize<output_json::OutputDefinitionSpec>(output, document);
    if (!encoded.has_value())
    {
        document.clear();
    }

    return document;
}

[[nodiscard]] inline std::string_view outputKey(const JsonObjectConst outputConfig)
{
    return outputConfig[rendering_json::Detail::OutputJsonKeys::Key] | "";
}

[[nodiscard]] inline std::string_view outputTitle(const JsonObjectConst outputConfig)
{
    return outputConfig[rendering_json::Detail::OutputJsonKeys::Title] | "";
}

[[nodiscard]] inline std::string_view outputKey(const OutputDefinition& output)
{
    if (const auto* strip = std::get_if<output_json::StripOutputDefinitionDocument>(&output.value))
    {
        return strip->key;
    }

    if (const auto* pwm = std::get_if<output_json::PwmLightOutputDefinitionDocument>(&output.value))
    {
        return pwm->key;
    }

    const auto* unknown = std::get_if<output_json::UnknownOutputDefinitionDocument>(&output.value);
    return unknown == nullptr ? std::string_view{} : outputKey(unknown->document.as<JsonObjectConst>());
}

[[nodiscard]] inline std::string_view outputTitle(const OutputDefinition& output)
{
    if (const auto* strip = std::get_if<output_json::StripOutputDefinitionDocument>(&output.value))
    {
        return strip->title.has_value() ? std::string_view(*strip->title) : std::string_view{};
    }

    if (const auto* pwm = std::get_if<output_json::PwmLightOutputDefinitionDocument>(&output.value))
    {
        return pwm->title.has_value() ? std::string_view(*pwm->title) : std::string_view{};
    }

    const auto* unknown = std::get_if<output_json::UnknownOutputDefinitionDocument>(&output.value);
    return unknown == nullptr ? std::string_view{} : outputTitle(unknown->document.as<JsonObjectConst>());
}

[[nodiscard]] inline uint32_t outputLength(const OutputDefinition& output)
{
    if (const auto* strip = std::get_if<output_json::StripOutputDefinitionDocument>(&output.value))
    {
        return strip->length.value_or(0U);
    }

    if (std::holds_alternative<output_json::PwmLightOutputDefinitionDocument>(output.value))
    {
        return 0U;
    }

    const auto* unknown = std::get_if<output_json::UnknownOutputDefinitionDocument>(&output.value);
    return unknown == nullptr
               ? 0U
               : unknown->document.as<JsonObjectConst>()[rendering_json::Detail::OutputJsonKeys::Length] | 0U;
}

inline OutputDefinition::OutputDefinition(JsonDocument documentValue)
{
    const auto decoded = lumalink::json::deserialize<OutputDefinition, output_json::OutputDefinitionSpec>(documentValue);
    if (decoded.has_value())
    {
        *this = *decoded;
        return;
    }

    value = output_json::UnknownOutputDefinitionDocument(std::move(documentValue));
}

inline OutputDefinition::OutputDefinition(const JsonObjectConst json)
{
    JsonDocument document;
    document.set(json);

    const auto decoded = lumalink::json::deserialize<OutputDefinition, output_json::OutputDefinitionSpec>(document);
    if (decoded.has_value())
    {
        *this = *decoded;
        return;
    }

    value = output_json::UnknownOutputDefinitionDocument(json);
}

} // namespace lumalink

namespace lumalink::json
{

template <>
struct decoder<lumalink::output_json::OutputDefinitionSpec, lumalink::OutputDefinition>
{
    static expected<lumalink::OutputDefinition> decode(const JsonVariantConst source, const decode_state& state)
    {
        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(lumalink::json::detail::make_error<lumalink::output_json::OutputDefinitionSpec>(
                error_code::unexpected_type,
                state.context,
                "expected object"));
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();
        const std::string key = object[lumalink::rendering_json::Detail::OutputJsonKeys::Key] | "";
        const std::optional<std::string> title = lumalink::output_json::detail::optionalString(
            object, lumalink::rendering_json::Detail::OutputJsonKeys::Title);
        const std::optional<bool> enabled = lumalink::output_json::detail::optionalBool(
            object, lumalink::rendering_json::Detail::OutputJsonKeys::Enabled);

        const std::string driver = object[lumalink::rendering_json::Detail::OutputJsonKeys::Driver] | "";
        if (!driver.empty())
        {
            lumalink::output_json::PwmLightOutputDefinitionDocument document;
            document.key = key;
            document.title = title;
            document.enabled = enabled;
            document.driver = driver;
            document.channelPins = lumalink::output_json::detail::decodeChannelPins(object);
            document.providerId = lumalink::output_json::detail::optionalString(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::ProviderId);
            document.pixelBacked = lumalink::output_json::detail::optionalBool(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::PixelBacked);
            return lumalink::OutputDefinition(std::move(document));
        }

        const std::string type = object[lumalink::rendering_json::Detail::OutputJsonKeys::Type] | "";
        if (!type.empty())
        {
            lumalink::output_json::StripOutputDefinitionDocument document;
            document.key = key;
            document.title = title;
            document.enabled = enabled;
            document.type = type;
            document.length = lumalink::output_json::detail::optionalUnsigned<uint32_t>(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Length);
            document.reversed = lumalink::output_json::detail::optionalBool(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Reversed);
            document.invertedOutput = lumalink::output_json::detail::optionalBool(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::InvertedOutput);
            document.invertGamma = lumalink::output_json::detail::optionalBool(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::InvertGamma);
            document.gammaMethod = lumalink::output_json::detail::optionalString(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::GammaMethod);
            document.autoWhiteLevel = lumalink::output_json::detail::optionalBool(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::AutoWhiteLevel);
            document.colorOrder = lumalink::output_json::detail::optionalString(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::ColorOrder);
            document.protocolColorModel = lumalink::output_json::detail::optionalString(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::ProtocolColorModel);
            document.timing = lumalink::output_json::detail::decodeTiming(object);
            document.idleHigh = lumalink::output_json::detail::optionalBool(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::IdleHigh);
            document.pin = lumalink::output_json::detail::optionalUnsigned<uint8_t>(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Pin);

            const JsonArrayConst pins = object[lumalink::rendering_json::Detail::OutputJsonKeys::Pins].as<JsonArrayConst>();
            if (!pins.isNull())
            {
                document.pins.reserve(pins.size());
                for (JsonVariantConst pin : pins)
                {
                    document.pins.push_back(static_cast<uint8_t>(pin | 0U));
                }
            }

            document.pioUnit = lumalink::output_json::detail::optionalUnsigned<uint8_t>(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::PioUnit);
            document.frequencyKHz = lumalink::output_json::detail::optionalUnsigned<uint32_t>(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::FrequencyKHz);
            document.providerId = lumalink::output_json::detail::optionalString(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::ProviderId);
            document.pixelBacked = lumalink::output_json::detail::optionalBool(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::PixelBacked);
            return lumalink::OutputDefinition(std::move(document));
        }

        JsonDocument document;
        document.set(object);
        return lumalink::OutputDefinition(lumalink::output_json::UnknownOutputDefinitionDocument(std::move(document)));
    }
};

template <>
struct encoder<lumalink::output_json::OutputDefinitionSpec, lumalink::OutputDefinition>
{
    static expected_void encode(const lumalink::OutputDefinition& value, JsonVariant destination,
                                const encode_state& /*state*/)
    {
        JsonObject object = destination.to<JsonObject>();
        if (const auto* unknown = std::get_if<lumalink::output_json::UnknownOutputDefinitionDocument>(&value.value))
        {
            object.set(unknown->document.as<JsonVariantConst>());
            return {};
        }

        if (const auto* strip = std::get_if<lumalink::output_json::StripOutputDefinitionDocument>(&value.value))
        {
            object[lumalink::rendering_json::Detail::OutputJsonKeys::Key] = strip->key;
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Title, strip->title);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Enabled, strip->enabled);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::ProviderId, strip->providerId);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::PixelBacked, strip->pixelBacked);
            object[lumalink::rendering_json::Detail::OutputJsonKeys::Type] = strip->type;
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Length, strip->length);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Reversed, strip->reversed);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::InvertedOutput, strip->invertedOutput);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::InvertGamma, strip->invertGamma);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::GammaMethod, strip->gammaMethod);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::AutoWhiteLevel, strip->autoWhiteLevel);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::ColorOrder, strip->colorOrder);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::ProtocolColorModel,
                strip->protocolColorModel);
            if (strip->timing.has_value())
            {
                JsonObject timing = object[lumalink::rendering_json::Detail::OutputJsonKeys::Timing].to<JsonObject>();
                lumalink::output_json::detail::encodeTiming(*strip->timing, timing);
            }
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::IdleHigh, strip->idleHigh);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Pin, strip->pin);
            if (!strip->pins.empty())
            {
                JsonArray pins = object[lumalink::rendering_json::Detail::OutputJsonKeys::Pins].to<JsonArray>();
                for (const uint8_t pin : strip->pins)
                {
                    pins.add(pin);
                }
            }
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::PioUnit, strip->pioUnit);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::FrequencyKHz, strip->frequencyKHz);
            return {};
        }

        const auto* pwm = std::get_if<lumalink::output_json::PwmLightOutputDefinitionDocument>(&value.value);
        if (pwm != nullptr)
        {
            object[lumalink::rendering_json::Detail::OutputJsonKeys::Key] = pwm->key;
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Title, pwm->title);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::Enabled, pwm->enabled);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::ProviderId, pwm->providerId);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::rendering_json::Detail::OutputJsonKeys::PixelBacked, pwm->pixelBacked);
            object[lumalink::rendering_json::Detail::OutputJsonKeys::Driver] = pwm->driver;
            if (pwm->channelPins.has_value())
            {
                JsonObject channelPins = object[lumalink::rendering_json::Detail::OutputJsonKeys::ChannelPins].to<JsonObject>();
                lumalink::output_json::detail::encodeChannelPins(*pwm->channelPins, channelPins);
            }
        }

        return {};
    }
};

} // namespace lumalink::json