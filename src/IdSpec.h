#pragma once

#include <LumaLinkJson.h>

#include <cctype>
#include <string_view>

namespace lumalink
{

inline bool isIdSeparator(const char value)
{
    return value == '-' || value == '.' || value == '_';
}

inline bool isValidIdPattern(const std::string_view id)
{
    if (id.empty())
    {
        return false;
    }

    bool previousSeparator = false;
    for (std::size_t index = 0; index < id.size(); ++index)
    {
        const char current = id[index];
        if (isIdSeparator(current))
        {
            if (index == 0 || index + 1 == id.size() || previousSeparator)
            {
                return false;
            }

            previousSeparator = true;
            continue;
        }

        const unsigned char currentCharacter = static_cast<unsigned char>(current);
        if (std::islower(currentCharacter) == 0 && std::isdigit(currentCharacter) == 0)
        {
            return false;
        }

        previousSeparator = false;
    }

    return true;
}

using IdSpec = lumalink::json::spec::string<
    lumalink::json::opts::not_empty<"id is required">,
    lumalink::json::opts::pattern<isValidIdPattern,
                                  "^[a-z0-9]+(?:[-._][a-z0-9]+)*$",
                                  "id must contain only lowercase letters, digits, and single separators">>;

} // namespace lumalink