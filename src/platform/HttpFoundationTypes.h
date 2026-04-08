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

} // namespace lumalink::http_foundation