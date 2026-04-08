#pragma once

#include <LumaLinkJson.h>

namespace lumalink::config_json
{

template <typename ValueSpec>
using NamedValueSpec = lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                                    lumalink::json::spec::field<"value", ValueSpec>>;

} // namespace lumalink::config_json