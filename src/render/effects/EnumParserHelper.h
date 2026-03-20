#pragma once
#include <span>
#include <string_view>
namespace PicoLED::Render::EffectsHelper
{

template <typename TEnum>
[[nodiscard]] inline TEnum parseEnumValue(const std::string_view value,
                                          const std::span<const std::pair<std::string_view, TEnum>>& mapping,
                                          const TEnum defaultValue)
{
    for (const auto& [name, enumValue] : mapping)
    {
        if (name == value)
        {
            return enumValue;
        }
    }

    return defaultValue;
}
template <typename TEnum>
[[nodiscard]] inline std::string_view
enumValueToString(const TEnum value, const std::span<const std::pair<std::string_view, TEnum>>& mapping,
                  const std::string_view defaultString)
{
    for (const auto& [name, enumValue] : mapping)
    {
        if (enumValue == value)
        {
            return name;
        }
    }

    return defaultString;
}
} // namespace PicoLED::Render::EffectsHelper