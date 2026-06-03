#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>

#include <LumaLinkJson.h>

#include "colors/Color.h"

namespace lumalink::render_stream
{

struct CapturedSegment
{
    std::string key{};
    uint32_t pixelCount = 0;
    std::vector<lw::Color> pixels{};
};

struct CapturedFrame
{
    uint32_t tick = 0;
    std::vector<CapturedSegment> segments{};
};

namespace detail
{

using CapturedSegmentSchemaSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"key", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"pixelCount", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"pixels", lumalink::json::spec::string<>>>;

class CapturedSegmentCodec
{
  public:
    template <typename InnerSpec, typename T>
    static lumalink::json::expected_void encode(const T& value, JsonVariant destination,
                                                const lumalink::json::encode_state& state)
    {
        static_assert(std::is_same_v<T, CapturedSegment>, "CapturedSegmentCodec only supports CapturedSegment");

        JsonObject obj = destination.to<JsonObject>();
        obj["key"] = value.key;
        obj["pixelCount"] = value.pixelCount;

        std::string hex;
        hex.reserve(value.pixels.size() * 10U);
        for (const lw::Color& pixel : value.pixels)
        {
            const auto c8 = [](lw::Color::ComponentType c) -> uint8_t
            { return static_cast<uint8_t>((static_cast<uint32_t>(c) + 128U) / 257U); };

            char buf[11]{};
            std::snprintf(buf, sizeof(buf), "%02X%02X%02X%02X%02X", c8(pixel['R']), c8(pixel['G']),
                          c8(pixel['B']), c8(pixel['C']), c8(pixel['W']));
            hex += buf;
        }
        obj["pixels"] = hex;

        return {};
    }

    template <typename InnerSpec, typename T>
    static lumalink::json::expected<T> decode(const JsonVariantConst, const lumalink::json::decode_state& state)
    {
        return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
            lumalink::json::error_code::validation_failed, state.context,
            "CapturedSegment is encode-only; decoding is not supported"));
    }

    template <typename InnerSpec> static lumalink::json::expected_void emit_schema(JsonVariant destination)
    {
        return lumalink::json::generate_schema<InnerSpec>(destination);
    }
};

} // namespace detail

using CapturedSegmentSpec =
    lumalink::json::spec::with_codec<detail::CapturedSegmentSchemaSpec, detail::CapturedSegmentCodec>;

using CapturedFrameSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"tick", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<CapturedSegmentSpec>>>;

} // namespace lumalink::render_stream
