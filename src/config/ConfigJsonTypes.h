#pragma once

#include <string>

namespace lumalink
{

template <typename TValue> struct NamedValue
{
    std::string id;
    TValue value;

    [[nodiscard]] bool operator==(const NamedValue<TValue>& other) const = default;
};

} // namespace lumalink