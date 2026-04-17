#pragma once

#include <any>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace lumalink
{

struct OutputDefinitionVariant
{
    virtual ~OutputDefinitionVariant() = default;

    bool operator==(const OutputDefinitionVariant& other) const = default;
};

struct OutputDefinitionInfo
{
    std::optional<std::string> title = std::nullopt;
    bool enabled = false;
    uint32_t length = 0U;
    std::string type;
};

struct OutputDefinition
{
    std::string key;
    OutputDefinitionInfo info;
    std::any variant{};

    OutputDefinition() = default;

    template <typename TVariant> const TVariant* tryAs() const { return std::any_cast<TVariant>(&variant); }
};

inline std::string_view outputKey(const OutputDefinition& output)
{
    return output.key;
}

inline std::string_view outputTitle(const OutputDefinition& output)
{
    return output.info.title.has_value() ? std::string_view(*output.info.title) : std::string_view{};
}

inline uint32_t outputLength(const OutputDefinition& output)
{
    return output.info.length;
}

} // namespace lumalink