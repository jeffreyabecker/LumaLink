#pragma once

#include <array>

#include <LumaLinkJson.h>

#include "config/ConfigJsonSpecs.h"
#include "platform/HttpFoundationTypes.h"

namespace lumalink::http_foundation_json
{

using ProblemResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"code", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"message", lumalink::json::spec::string<>>>;

using AcceptedOutcomeSpec = lumalink::json::spec::string<>;

using MutationOutcomeSpec = lumalink::json::spec::string<>;

using ScalarValueSpec = lumalink::json::spec::any<>;

template <typename ValueSpec> using NamedValueSpec = lumalink::config_json::NamedValueSpec<ValueSpec>;

} // namespace lumalink::http_foundation_json
