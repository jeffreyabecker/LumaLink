#pragma once

#include <cstdint>
#include <limits>
#include <type_traits>
#include <concepts>

namespace PicoLED::Render::EffectsHelper
{
    template <size_t IntegerBits, size_t FractionalBits, typename TUnderlying = int32_t>
    struct FixedQ
    {
        static_assert(IntegerBits + FractionalBits <= (sizeof(TUnderlying) * 8), "FixedQ size exceeds underlying type");
        static_assert(std::is_integral_v<TUnderlying>, "TUnderlying must be integral");

        using underlying_type = TUnderlying;

        TUnderlying raw{};

        static constexpr size_t kFractionalBits = FractionalBits;
        static constexpr size_t kIntegerBits = IntegerBits;
        static constexpr TUnderlying kScale = (TUnderlying{1} << FractionalBits);

        // Construction
        static constexpr FixedQ fromRaw(TUnderlying rawValue)
        {
            FixedQ v;
            v.raw = rawValue;
            return v;
        }

        static constexpr FixedQ fromInteger(TUnderlying integerValue)
        {
            const long long scaled = static_cast<long long>(integerValue) << FractionalBits;
            if (scaled > static_cast<long long>(std::numeric_limits<TUnderlying>::max()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::max());
            }
            if (scaled < static_cast<long long>(std::numeric_limits<TUnderlying>::min()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::min());
            }
            return fromRaw(static_cast<TUnderlying>(scaled));
        }

        static FixedQ fromFloat(float floatValue)
        {
            const float scaled = floatValue * static_cast<float>(kScale);
            const float rounded = scaled >= 0.0f ? (scaled + 0.5f) : (scaled - 0.5f);

            if (rounded > static_cast<float>(std::numeric_limits<TUnderlying>::max()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::max());
            }
            if (rounded < static_cast<float>(std::numeric_limits<TUnderlying>::min()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::min());
            }

            return fromRaw(static_cast<TUnderlying>(rounded));
        }

        // Decomposition
        [[nodiscard]] constexpr TUnderlying integerPart() const
        {
            return static_cast<TUnderlying>(raw >> kFractionalBits);
        }

        [[nodiscard]] constexpr TUnderlying fractionalPart() const
        {
            return static_cast<TUnderlying>(raw & (kScale - 1));
        }

        [[nodiscard]] constexpr int64_t magnitude() const
        {
            return raw < 0 ? -static_cast<int64_t>(raw) : static_cast<int64_t>(raw);
        }

        // FixedQ ↔ FixedQ comparison
        constexpr auto operator<=>(const FixedQ&) const = default;
        constexpr bool operator==(const FixedQ&) const = default;

        // FixedQ ↔ integral comparison
        template <std::integral I>
        constexpr bool operator==(I rhs) const
        {
            return raw == static_cast<TUnderlying>(static_cast<long long>(rhs) << kFractionalBits);
        }

        template <std::integral I>
        constexpr auto operator<=>(I rhs) const
        {
            const TUnderlying rhsRaw = static_cast<TUnderlying>(static_cast<long long>(rhs) << kFractionalBits);
            return raw <=> rhsRaw;
        }

        // FixedQ ↔ float comparison
        bool operator==(float rhs) const
        {
            return raw == fromFloat(rhs).raw;
        }

        auto operator<=>(float rhs) const
        {
            return raw <=> fromFloat(rhs).raw;
        }

        // Arithmetic: FixedQ ↔ FixedQ
        constexpr FixedQ operator+(FixedQ rhs) const
        {
            const long long v = static_cast<long long>(raw) + static_cast<long long>(rhs.raw);
            if (v > static_cast<long long>(std::numeric_limits<TUnderlying>::max()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::max());
            }
            if (v < static_cast<long long>(std::numeric_limits<TUnderlying>::min()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::min());
            }
            return fromRaw(static_cast<TUnderlying>(v));
        }

        constexpr FixedQ operator-(FixedQ rhs) const
        {
            const long long v = static_cast<long long>(raw) - static_cast<long long>(rhs.raw);
            if (v > static_cast<long long>(std::numeric_limits<TUnderlying>::max()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::max());
            }
            if (v < static_cast<long long>(std::numeric_limits<TUnderlying>::min()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::min());
            }
            return fromRaw(static_cast<TUnderlying>(v));
        }

        constexpr FixedQ operator-() const
        {
            if (raw == std::numeric_limits<TUnderlying>::min())
            {
                return fromRaw(std::numeric_limits<TUnderlying>::max());
            }
            return fromRaw(static_cast<TUnderlying>(-raw));
        }

        // Arithmetic: FixedQ ↔ integral scalar
        template <std::integral I>
        constexpr FixedQ operator*(I rhs) const
        {
            const long long v = static_cast<long long>(raw) * static_cast<long long>(rhs);
            if (v > static_cast<long long>(std::numeric_limits<TUnderlying>::max()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::max());
            }
            if (v < static_cast<long long>(std::numeric_limits<TUnderlying>::min()))
            {
                return fromRaw(std::numeric_limits<TUnderlying>::min());
            }
            return fromRaw(static_cast<TUnderlying>(v));
        }

        template <std::integral I>
        constexpr FixedQ operator/(I rhs) const
        {
            if (rhs == 0)
            {
                return fromRaw(raw >= 0 ? std::numeric_limits<TUnderlying>::max() : std::numeric_limits<TUnderlying>::min());
            }
            const long long v = static_cast<long long>(raw) / static_cast<long long>(rhs);
            return fromRaw(static_cast<TUnderlying>(v));
        }

        // Compound assignment
        constexpr FixedQ& operator+=(FixedQ rhs)
        {
            *this = *this + rhs;
            return *this;
        }

        constexpr FixedQ& operator-=(FixedQ rhs)
        {
            *this = *this - rhs;
            return *this;
        }

        template <std::integral I>
        constexpr FixedQ& operator*=(I rhs)
        {
            *this = *this * rhs;
            return *this;
        }

        template <std::integral I>
        constexpr FixedQ& operator/=(I rhs)
        {
            *this = *this / rhs;
            return *this;
        }

        // Conversion to integral — truncates fractional bits.
        explicit constexpr operator TUnderlying() const
        {
            return integerPart();
        }

        // Conversion to float — real-number value corresponding to raw/kScale
        explicit constexpr operator float() const
        {
            return static_cast<float>(raw) / static_cast<float>(kScale);
        }

        [[nodiscard]] static constexpr FixedQ zero()
        {
            return fromRaw(TUnderlying{0});
        }
    };

} // namespace PicoLED::Render::EffectsHelper
