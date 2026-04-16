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

using PaletteSampleOptionsColor = lw::colors::palettes::PaletteSampleOptions<lw::Color>;

using TieBreakPolicySpec = lumalink::json::spec::enum_string<
	lw::colors::palettes::TieBreakPolicy,
	lumalink::json::spec::enum_values<
		lumalink::json::spec::enum_value<
			lw::colors::palettes::TieBreakPolicy::Stable,
			"stable",
			lumalink::json::schema_meta::title<"Stable">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::TieBreakPolicy::Left,
			"left",
			lumalink::json::schema_meta::title<"Left">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::TieBreakPolicy::Right,
			"right",
			lumalink::json::schema_meta::title<"Right">>>>;

using PaletteSampleWrapModeSpec = lumalink::json::spec::enum_string<
	lw::colors::palettes::WrapMode,
	lumalink::json::spec::enum_values<
		lumalink::json::spec::enum_value<
			lw::colors::palettes::WrapMode::Clamp,
			"clamp",
			lumalink::json::schema_meta::title<"Clamp">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::WrapMode::Circular,
			"circular",
			lumalink::json::schema_meta::title<"Circular">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::WrapMode::Mirror,
			"mirror",
			lumalink::json::schema_meta::title<"Mirror">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::WrapMode::HoldFirst,
			"hold_first",
			lumalink::json::schema_meta::title<"Hold First">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::WrapMode::HoldLast,
			"hold_last",
			lumalink::json::schema_meta::title<"Hold Last">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::WrapMode::Blackout,
			"blackout",
			lumalink::json::schema_meta::title<"Blackout">>>>;

using PaletteSampleBlendModeSpec = lumalink::json::spec::enum_string<
	lw::colors::palettes::BlendMode,
	lumalink::json::spec::enum_values<
		lumalink::json::spec::enum_value<
			lw::colors::palettes::BlendMode::Linear,
			"linear",
			lumalink::json::schema_meta::title<"Linear">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::BlendMode::Nearest,
			"nearest",
			lumalink::json::schema_meta::title<"Nearest">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::BlendMode::Step,
			"step",
			lumalink::json::schema_meta::title<"Step">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::BlendMode::HoldMidpoint,
			"hold_midpoint",
			lumalink::json::schema_meta::title<"Hold Midpoint">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::BlendMode::Smoothstep,
			"smoothstep",
			lumalink::json::schema_meta::title<"Smoothstep">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::BlendMode::Cubic,
			"cubic",
			lumalink::json::schema_meta::title<"Cubic">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::BlendMode::Cosine,
			"cosine",
			lumalink::json::schema_meta::title<"Cosine">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::BlendMode::GammaLinear,
			"gamma_linear",
			lumalink::json::schema_meta::title<"Gamma Linear">>,
		lumalink::json::spec::enum_value<
			lw::colors::palettes::BlendMode::DitheredLinear,
			"dithered_linear",
			lumalink::json::schema_meta::title<"Dithered Linear">>>>;



using ColorComponentSpec = json::spec::integer<
	json::opts::min_max_value<0, static_cast<uint32_t>(lw::Color::MaxComponent),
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

inline int hexNibbleValue(const char character)
{
	if (character >= '0' && character <= '9')
	{
		return character - '0';
	}

	if (character >= 'a' && character <= 'f')
	{
		return 10 + (character - 'a');
	}

	if (character >= 'A' && character <= 'F')
	{
		return 10 + (character - 'A');
	}

	return -1;
}

inline lw::Color::ComponentType componentFromRgb8Pair(const char high, const char low)
{
	const int highNibble = hexNibbleValue(high);
	const int lowNibble = hexNibbleValue(low);
	const uint32_t rgb8Value = static_cast<uint32_t>((highNibble << 4) | lowNibble);
	return static_cast<lw::Color::ComponentType>((rgb8Value * static_cast<uint32_t>(lw::Color::MaxComponent) + 127U) /
													255U);
}

inline char uppercaseHexDigit(const uint8_t value)
{
	return static_cast<char>(value < 10U ? ('0' + value) : ('A' + (value - 10U)));
}

inline uint8_t rgb8FromComponent(const lw::Color::ComponentType value)
{
	return static_cast<uint8_t>((static_cast<uint32_t>(value) * 255U +
										 static_cast<uint32_t>(lw::Color::MaxComponent) / 2U) /
									 static_cast<uint32_t>(lw::Color::MaxComponent));
}

inline std::string encodeRgb8String(const lw::Color& color)
{
	const uint8_t red = rgb8FromComponent(color['R']);
	const uint8_t green = rgb8FromComponent(color['G']);
	const uint8_t blue = rgb8FromComponent(color['B']);

	std::string encoded(6, '0');
	encoded[0] = uppercaseHexDigit(static_cast<uint8_t>(red >> 4U));
	encoded[1] = uppercaseHexDigit(static_cast<uint8_t>(red & 0x0FU));
	encoded[2] = uppercaseHexDigit(static_cast<uint8_t>(green >> 4U));
	encoded[3] = uppercaseHexDigit(static_cast<uint8_t>(green & 0x0FU));
	encoded[4] = uppercaseHexDigit(static_cast<uint8_t>(blue >> 4U));
	encoded[5] = uppercaseHexDigit(static_cast<uint8_t>(blue & 0x0FU));
	return encoded;
}

class Rgb8ColorCodec
{
  public:
	template <typename InnerSpec, typename T>
	static json::expected<T> decode(const JsonVariantConst source, const json::decode_state& state)
	{
		static_assert(std::is_same_v<T, lw::Color>, "Rgb8ColorCodec only supports lw::Color");

		const auto encodedColor = json::deserialize<std::string, Rgb8StringSpec>(source);
		if (!encodedColor.has_value())
		{
			return std::unexpected(encodedColor.error());
		}

		return lw::Color{
			componentFromRgb8Pair((*encodedColor)[0], (*encodedColor)[1]),
			componentFromRgb8Pair((*encodedColor)[2], (*encodedColor)[3]),
			componentFromRgb8Pair((*encodedColor)[4], (*encodedColor)[5]),
			static_cast<lw::Color::ComponentType>(0),
			static_cast<lw::Color::ComponentType>(0),
		};
	}

	template <typename InnerSpec, typename T>
	static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state&)
	{
		static_assert(std::is_same_v<T, lw::Color>, "Rgb8ColorCodec only supports lw::Color");
		return json::serialize<Rgb8StringSpec>(encodeRgb8String(value), destination);
	}
};

using Rgb8ColorSpec = json::spec::with_codec<Rgb8StringSpec, Rgb8ColorCodec>;

using PaletteSampleOptionsObjectSpec = json::spec::object<
	json::spec::field<"brightnessScale", ColorComponentSpec>,
	json::spec::field<"outOfRangeColor", Rgb8ColorSpec>,
	json::spec::field<"wrapMode", PaletteSampleWrapModeSpec>,
	json::spec::field<"blendMode", PaletteSampleBlendModeSpec>,
	json::spec::field<"tieBreakPolicy", TieBreakPolicySpec>,
	json::spec::field<"quantizedLevels", QuantizedLevelsSpec>,
	json::spec::field<"scaledSampleCount", json::spec::integer<>>>;

struct PaletteSampleOptionsBinding
{
	using model_type = PaletteSampleOptionsColor;

	static constexpr auto members = std::make_tuple(
		&PaletteSampleOptionsColor::brightnessScale,
		&PaletteSampleOptionsColor::outOfRangeColor,
		&PaletteSampleOptionsColor::wrapMode,
		&PaletteSampleOptionsColor::blendMode,
		&PaletteSampleOptionsColor::tieBreakPolicy,
		&PaletteSampleOptionsColor::quantizedLevels,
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

	template <typename InnerSpec>
	static json::expected_void emit_schema(JsonVariant destination)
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
