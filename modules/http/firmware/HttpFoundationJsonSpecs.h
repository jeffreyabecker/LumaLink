#pragma once

#include <array>

#include <json.h>

#include "config/ConfigJsonSpecs.h"
#include "platform/HttpFoundationTypes.h"

namespace lumalink::http_foundation_json
{

using ProblemResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"code", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"message", lumalink::json::spec::string<>>>;

using AcceptedEnvelopeSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"outcome", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"previousStateVersion",
                                lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

using MutationEnvelopeSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"outcome", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"previousStateVersion",
                                lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

using ScalarValueSpec = lumalink::json::spec::any<>;

template <typename ValueSpec> using NamedValueSpec = lumalink::config_json::NamedValueSpec<ValueSpec>;

} // namespace lumalink::http_foundation_json
