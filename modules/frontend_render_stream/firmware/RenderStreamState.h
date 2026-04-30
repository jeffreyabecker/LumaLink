#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "colors/Color.h"

#include <LumaLinkJson.h>

namespace lumalink::render_stream
{

inline constexpr std::string_view SnapshotMessageType = "render.snapshot";

inline uint32_t packColorToRgb8(const lw::Color& color)
{
    const uint32_t red = static_cast<uint32_t>(color['R'] >> 8U);
    const uint32_t green = static_cast<uint32_t>(color['G'] >> 8U);
    const uint32_t blue = static_cast<uint32_t>(color['B'] >> 8U);
    return (red << 16U) | (green << 8U) | blue;
}

struct SegmentSnapshot
{
    bool enabled = true;
    uint64_t sequence = 0;
    std::vector<lw::Color> pixels;
};

struct SnapshotState
{
    uint64_t sequence = 0;
    std::map<std::string, SegmentSnapshot, std::less<>> segments;
};

class PixelsCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst, const json::decode_state& state)
    {
        static_assert(std::is_same_v<T, std::vector<lw::Color>>, "PixelsCodec only supports std::vector<lw::Color>");

        return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed, state.context,
                                                                   "pixel decoding is not supported"));
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state&)
    {
        static_assert(std::is_same_v<T, std::vector<lw::Color>>, "PixelsCodec only supports std::vector<lw::Color>");

        std::vector<uint32_t> packedPixels;
        packedPixels.reserve(value.size());

        for (const lw::Color& color : value)
        {
            packedPixels.push_back(packColorToRgb8(color));
        }

        const auto* pixelsData = reinterpret_cast<const uint8_t*>(packedPixels.data());
        const size_t pixelsBytes = packedPixels.size() * sizeof(uint32_t);
        destination.set(MsgPackBinary(pixelsData, pixelsBytes));
        return {};
    }
};

using PixelsSpec = json::spec::with_codec<json::spec::any<>, PixelsCodec>;

using SegmentSnapshotSchemaSpec =
    json::spec::object<json::spec::field<"enabled", json::spec::boolean<>>,
                       json::spec::field<"sequence", json::spec::integer<>>, json::spec::field<"pixels", PixelsSpec>>;

class SegmentSnapshotCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state& state)
    {
        static_assert(std::is_same_v<T, SegmentSnapshot>, "SegmentSnapshotCodec only supports SegmentSnapshot");

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::unexpected_type, state.context,
                                                                       "expected object"));
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();
        SegmentSnapshot snapshot;
        snapshot.enabled = object["enabled"] | true;
        snapshot.sequence = object["sequence"] | 0U;
        return snapshot;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state& state)
    {
        static_assert(std::is_same_v<T, SegmentSnapshot>, "SegmentSnapshotCodec only supports SegmentSnapshot");

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        object["enabled"] = value.enabled;
        object["sequence"] = value.sequence;

        const auto encodedPixels = json::serialize<PixelsSpec>(value.pixels, object["pixels"]);
        if (!encodedPixels.has_value())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::validation_failed,
                                                                       state.context, encodedPixels.error().message));
        }

        return {};
    }
};

using SegmentSnapshotSpec = json::spec::with_codec<SegmentSnapshotSchemaSpec, SegmentSnapshotCodec>;

using SnapshotStateSchemaSpec = json::spec::object<json::spec::field<"type", json::spec::string<>>,
                                                   json::spec::field<"sequence", json::spec::integer<>>,
                                                   json::spec::field<"segments", json::spec::any<>>>;

class SnapshotStateCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state& state)
    {
        static_assert(std::is_same_v<T, SnapshotState>, "SnapshotStateCodec only supports SnapshotState");

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(json::error_code::unexpected_type, state.context,
                                                                       "expected object"));
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();
        const std::string_view type = object["type"] | "";
        if (type != SnapshotMessageType)
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(
                json::error_code::validation_failed, state.context, "unexpected render snapshot type"));
        }

        SnapshotState snapshot;
        snapshot.sequence = object["sequence"] | 0U;

        const JsonObjectConst segments = object["segments"].as<JsonObjectConst>();
        for (const JsonPairConst entry : segments)
        {
            const auto decodedSegment = json::deserialize<SegmentSnapshot, SegmentSnapshotSpec>(entry.value());
            if (!decodedSegment.has_value())
            {
                return std::unexpected(json::detail::make_error<InnerSpec>(
                    json::error_code::validation_failed, state.context, decodedSegment.error().message));
            }

            snapshot.segments.emplace(std::string(entry.key().c_str()), std::move(decodedSegment.value()));
        }

        return snapshot;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state& state)
    {
        static_assert(std::is_same_v<T, SnapshotState>, "SnapshotStateCodec only supports SnapshotState");

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        object["type"] = SnapshotMessageType.data();
        object["sequence"] = value.sequence;

        JsonObject segments = object["segments"].to<JsonObject>();
        for (const auto& [segmentKey, segment] : value.segments)
        {
            JsonObject segmentObject = segments[segmentKey].template to<JsonObject>();
            const auto encodedSegment = json::serialize<SegmentSnapshotSpec>(segment, segmentObject);
            if (!encodedSegment.has_value())
            {
                return std::unexpected(json::detail::make_error<InnerSpec>(
                    json::error_code::validation_failed, state.context, encodedSegment.error().message));
            }
        }

        return {};
    }
};

using SnapshotStateSpec = json::spec::with_codec<SnapshotStateSchemaSpec, SnapshotStateCodec>;

} // namespace lumalink::render_stream