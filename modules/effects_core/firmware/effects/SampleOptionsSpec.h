#pragma once

#include <LumaLinkJson.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <tuple>
#include <utility>

#include "colors/Color.h"
#include "colors/palette/Sampling.h"

namespace lumalink::effects
{

namespace detail
{

namespace spec = lumalink::json::spec;
namespace schema_meta = lumalink::json::schema_meta;

template <lumalink::json::fixed_string Key, typename ValueSpec, typename... Options>
using field = spec::field<Key, ValueSpec, Options...>;

using PaletteSampleOptionsColor = lw::colors::palettes::PaletteSampleOptions<lw::Color>;

using TieBreakPolicySpec = spec::enum_string<
    lw::colors::palettes::TieBreakPolicy,
    spec::enum_values<spec::enum_value<lw::colors::palettes::TieBreakPolicy::Stable, "stable",
                                        schema_meta::title<"Stable">>,
                      spec::enum_value<lw::colors::palettes::TieBreakPolicy::Left, "left",
                                        schema_meta::title<"Left">>,
                      spec::enum_value<lw::colors::palettes::TieBreakPolicy::Right, "right",
                                        schema_meta::title<"Right">>>>;

using PaletteSampleWrapModeSpec = spec::enum_string<
    lw::colors::palettes::WrapMode,
    spec::enum_values<spec::enum_value<lw::colors::palettes::WrapMode::Clamp, "clamp",
                                        schema_meta::title<"Clamp">>,
                      spec::enum_value<lw::colors::palettes::WrapMode::Circular, "circular",
                                        schema_meta::title<"Circular">>,
                      spec::enum_value<lw::colors::palettes::WrapMode::Mirror, "mirror",
                                        schema_meta::title<"Mirror">>,
                      spec::enum_value<lw::colors::palettes::WrapMode::HoldFirst, "hold_first",
                                        schema_meta::title<"Hold First">>,
                      spec::enum_value<lw::colors::palettes::WrapMode::HoldLast, "hold_last",
                                        schema_meta::title<"Hold Last">>,
                      spec::enum_value<lw::colors::palettes::WrapMode::Blackout, "blackout",
                                        schema_meta::title<"Blackout">>>>;

using PaletteSampleBlendModeSpec = spec::enum_string<
    lw::colors::palettes::BlendMode,
    spec::enum_values<spec::enum_value<lw::colors::palettes::BlendMode::Linear, "linear",
                                        schema_meta::title<"Linear">>,
                      spec::enum_value<lw::colors::palettes::BlendMode::Nearest, "nearest",
                                        schema_meta::title<"Nearest">>,
                      spec::enum_value<lw::colors::palettes::BlendMode::Step, "step",
                                        schema_meta::title<"Step">>,
                      spec::enum_value<lw::colors::palettes::BlendMode::HoldMidpoint, "hold_midpoint",
                                        schema_meta::title<"Hold Midpoint">>,
                      spec::enum_value<lw::colors::palettes::BlendMode::Smoothstep, "smoothstep",
                                        schema_meta::title<"Smoothstep">>,
                      spec::enum_value<lw::colors::palettes::BlendMode::Cubic, "cubic",
                                        schema_meta::title<"Cubic">>,
                      spec::enum_value<lw::colors::palettes::BlendMode::Cosine, "cosine",
                                        schema_meta::title<"Cosine">>,
                      spec::enum_value<lw::colors::palettes::BlendMode::GammaLinear, "gamma_linear",
                                        schema_meta::title<"Gamma Linear">>,
                      spec::enum_value<lw::colors::palettes::BlendMode::DitheredLinear, "dithered_linear",
                                        schema_meta::title<"Dithered Linear">>>>;

using ColorComponentSpec =
    json::spec::integer<json::opts::min_max_value<0, static_cast<uint32_t>(lw::Color::MaxComponent),
                                                  "color component must be within the lw::Color component range">>;

using QuantizedLevelsSpec =
    json::spec::integer<json::opts::min_max_value<0, 255, "quantizedLevels must be between 0 and 255">>;

inline bool isRgb8String(const std::string_view value)
{
    if (value.size() != 6U)
    {
        return false;
    }

    for (const char character : value)
    {
        const bool isDigit = character >= '0' && character <= '9';
        const bool isLowerHex = character >= 'a' && character <= 'f';
        const bool isUpperHex = character >= 'A' && character <= 'F';
        if (!isDigit && !isLowerHex && !isUpperHex)
        {
            return false;
        }
    }

    return true;
}

using Rgb8StringSpec = json::spec::string<
    json::opts::pattern<isRgb8String, "^[0-9A-Fa-f]{6}$", "RGB8 color must be exactly 6 hex digits">>;

class Rgb8ColorCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state&)
    {
        static_assert(std::is_same_v<T, lw::Color>, "Rgb8ColorCodec only supports lw::Color");

        const auto encodedColor = json::deserialize<std::string, Rgb8StringSpec>(source);
        if (!encodedColor.has_value())
        {
            return std::unexpected(encodedColor.error());
        }

        lw::Color parsedColor{};
        if (!lw::Color::tryParse(encodedColor->c_str(), parsedColor))
        {
            return std::unexpected(
                json::error{json::error_code::validation_failed, {}, "RGB8 color must be exactly 6 hex digits"});
        }

        return parsedColor;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state&)
    {
        static_assert(std::is_same_v<T, lw::Color>, "Rgb8ColorCodec only supports lw::Color");

        std::array<char, lw::Color::serializedLength() + 1U> encoded{};
        if (!value.serialize(encoded.data(), encoded.size(), "RGB"))
        {
            return std::unexpected(
                json::error{json::error_code::validation_failed, {}, "failed to serialize RGB8 color"});
        }

        return json::serialize<Rgb8StringSpec>(std::string_view(encoded.data()), destination);
    }
};

using Rgb8ColorSpec = json::spec::with_codec<Rgb8StringSpec, Rgb8ColorCodec>;

using PaletteSampleOptionsObjectSpec = json::spec::object<
    field<"brightnessScale", ColorComponentSpec>, field<"outOfRangeColor", Rgb8ColorSpec>,
    field<"wrapMode", PaletteSampleWrapModeSpec>, field<"blendMode", PaletteSampleBlendModeSpec>,
    field<"tieBreakPolicy", TieBreakPolicySpec>, field<"quantizedLevels", QuantizedLevelsSpec>,
    field<"scaledSampleCount", json::spec::integer<>>>;

struct PaletteSampleOptionsBinding
{
    using model_type = PaletteSampleOptionsColor;

    static constexpr auto members =
        std::make_tuple(&PaletteSampleOptionsColor::brightnessScale, &PaletteSampleOptionsColor::outOfRangeColor,
                        &PaletteSampleOptionsColor::wrapMode, &PaletteSampleOptionsColor::blendMode,
                        &PaletteSampleOptionsColor::tieBreakPolicy, &PaletteSampleOptionsColor::quantizedLevels,
                        &PaletteSampleOptionsColor::scaledSampleCount);
};

class PaletteSampleOptionsBindingCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state& state)
    {
        static_assert(std::is_same_v<T, PaletteSampleOptionsColor>,
                      "PaletteSampleOptionsBindingCodec only supports PaletteSampleOptionsColor");

        return json::decoder<InnerSpec, T>::decode(source, state);
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state& state)
    {
        static_assert(std::is_same_v<T, PaletteSampleOptionsColor>,
                      "PaletteSampleOptionsBindingCodec only supports PaletteSampleOptionsColor");

        return json::encoder<InnerSpec, T>::encode(value, destination, state);
    }

    template <typename InnerSpec> static json::expected_void emit_schema(JsonVariant destination)
    {
        return json::generate_schema<typename InnerSpec::inner_spec>(destination);
    }
};

} // namespace detail

using PaletteSampleOptionsBoundObjectSpec =
    json::spec::with_object_binding<detail::PaletteSampleOptionsObjectSpec, detail::PaletteSampleOptionsBinding>;

using PaletteSampleOptionsSpec =
    json::spec::with_codec<PaletteSampleOptionsBoundObjectSpec, detail::PaletteSampleOptionsBindingCodec>;

using SampleOptionsSpec = PaletteSampleOptionsSpec;

} // namespace lumalink::effects
