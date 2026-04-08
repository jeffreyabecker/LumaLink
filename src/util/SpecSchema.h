// Lightweight wrapper utilities for generating JSON Schema from Specs.
#pragma once

#include <string>

namespace lumalink::json
{
template <typename Spec>
std::string generate_schema();
}

namespace lumalink::spec
{
// Returns a JSON-schema string for the provided Spec type by delegating to
// `lumalink::json::generate_schema<Spec>()`. This thin wrapper centralizes
// the callsite name used across the app and provides a single place to adapt
// arguments or result shaping later if needed.
template <typename Spec>
inline std::string generateSchemaFromSpec()
{
    return lumalink::json::generate_schema<Spec>();
}

} // namespace lumalink::spec
