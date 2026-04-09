#pragma once

#include <string>

#include <LumaLinkJson.h>

namespace lumalink
{

template <typename TValue> struct NamedValue
{
    std::string id;
    TValue value;

    [[nodiscard]] bool operator==(const NamedValue<TValue>& other) const = default;
};
template <typename ValueSpec>
using NamedValueSpec = lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                                    lumalink::json::spec::field<"value", ValueSpec>>;

} // namespace lumalink