#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "msgbus/MessageBusTypes.h"

namespace PicoLED::MsgBus::Detail
{

template <size_t N> struct StaticSchemaString
{
    std::array<char, N> value{};

    constexpr StaticSchemaString() = default;

    consteval StaticSchemaString(const char (&input)[N])
    {
        for (size_t index = 0; index < N; ++index)
        {
            value[index] = input[index];
        }
    }

    [[nodiscard]] constexpr operator std::string_view() const { return std::string_view(value.data(), N - 1); }
};

template <size_t N> StaticSchemaString(const char (&)[N]) -> StaticSchemaString<N>;

template <size_t NLeft, size_t NRight>
[[nodiscard]] consteval StaticSchemaString<NLeft + NRight - 1> operator+(const StaticSchemaString<NLeft>& left,
                                                                         const StaticSchemaString<NRight>& right)
{
    StaticSchemaString<NLeft + NRight - 1> combined;

    for (size_t index = 0; index < (NLeft - 1); ++index)
    {
        combined.value[index] = left.value[index];
    }

    for (size_t index = 0; index < NRight; ++index)
    {
        combined.value[(NLeft - 1) + index] = right.value[index];
    }

    return combined;
}

} // namespace PicoLED::MsgBus::Detail