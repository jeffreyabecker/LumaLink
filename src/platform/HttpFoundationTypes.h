#pragma once

#include <optional>
#include <string>

namespace lumalink::http_foundation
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

} // namespace lumalink::http_foundation