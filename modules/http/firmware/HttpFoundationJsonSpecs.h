#pragma once

#include <array>
#include <optional>
#include <string>

#include <json.h>

namespace lumalink::http_foundation_json
{

struct ProblemResponse
{
    std::string code;
    std::string message;

    [[nodiscard]] bool operator==(const ProblemResponse& other) const = default;
};

struct AcceptedEnvelope
{
    uint32_t schemaVersion = 1;
    std::string outcome = "accepted";
    std::optional<uint32_t> stateVersion = std::nullopt;
    std::optional<uint32_t> previousStateVersion = std::nullopt;

    [[nodiscard]] bool operator==(const AcceptedEnvelope& other) const = default;
};

struct MutationEnvelope
{
    uint32_t schemaVersion = 1;
    std::string outcome;
    uint32_t stateVersion = 0;
    std::optional<uint32_t> previousStateVersion = std::nullopt;

    [[nodiscard]] bool operator==(const MutationEnvelope& other) const = default;
};

template <typename TValue> struct NamedValue
{
    std::string id;
    TValue value;

    [[nodiscard]] bool operator==(const NamedValue<TValue>& other) const = default;
};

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

template <typename ValueSpec>
using NamedValueSpec = lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                                    lumalink::json::spec::field<"value", ValueSpec>>;

} // namespace lumalink::http_foundation_json
