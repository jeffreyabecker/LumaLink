#pragma once

#if !defined(__cpp_lib_expected) || (__cpp_lib_expected < 202202L)

#include <utility>

namespace std
{

template <typename TError> class unexpected
{
  public:
    constexpr explicit unexpected(const TError& error) : error_(error) {}

    constexpr explicit unexpected(TError&& error) : error_(std::move(error)) {}

    [[nodiscard]] constexpr TError& error() & { return error_; }

    [[nodiscard]] constexpr const TError& error() const& { return error_; }

  private:
    TError error_;
};

template <typename TError> unexpected(TError) -> unexpected<TError>;

template <typename TValue, typename TError> class expected
{
  public:
    constexpr expected(const TValue& value) : value_(value), hasValue_(true) {}

    constexpr expected(TValue&& value) : value_(std::move(value)), hasValue_(true) {}

    constexpr expected(const unexpected<TError>& error) : error_(error.error()), hasValue_(false) {}

    constexpr expected(unexpected<TError>&& error) : error_(std::move(error.error())), hasValue_(false) {}

    [[nodiscard]] constexpr bool has_value() const { return hasValue_; }

    [[nodiscard]] constexpr explicit operator bool() const { return has_value(); }

    [[nodiscard]] constexpr TValue& value() & { return value_; }

    [[nodiscard]] constexpr const TValue& value() const& { return value_; }

    [[nodiscard]] constexpr TError& error() & { return error_; }

    [[nodiscard]] constexpr const TError& error() const& { return error_; }

    [[nodiscard]] constexpr TValue* operator->() { return &value_; }

    [[nodiscard]] constexpr const TValue* operator->() const { return &value_; }

    [[nodiscard]] constexpr TValue& operator*() & { return value_; }

    [[nodiscard]] constexpr const TValue& operator*() const& { return value_; }

    template <typename U> [[nodiscard]] constexpr TValue value_or(U&& fallback) const
    {
        return hasValue_ ? value_ : static_cast<TValue>(std::forward<U>(fallback));
    }

  private:
    TValue value_{};
    TError error_{};
    bool hasValue_ = false;
};

} // namespace std

#else

#include <expected>

#endif