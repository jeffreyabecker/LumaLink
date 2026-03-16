#pragma once

#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "ColorTypes.h"

namespace PicoLED
{

namespace RenderingControl::Detail
{

[[nodiscard]] inline bool isDisplayColorComponent(const char value)
{
    switch (static_cast<char>(std::tolower(static_cast<unsigned char>(value))))
    {
        case 'r':
        case 'g':
        case 'b':
        case 'c':
        case 'w':
            return true;
        default:
            return false;
    }
}

[[nodiscard]] inline char displayColorStorageComponent(const char value)
{
    switch (static_cast<char>(std::tolower(static_cast<unsigned char>(value))))
    {
        case 'r':
            return 'R';
        case 'g':
            return 'G';
        case 'b':
            return 'B';
        case 'c':
            return 'C';
        case 'w':
            return 'W';
        default:
            return '\0';
    }
}

[[nodiscard]] inline int8_t decodeBase64Character(const char value)
{
    if (value >= 'A' && value <= 'Z')
    {
        return static_cast<int8_t>(value - 'A');
    }

    if (value >= 'a' && value <= 'z')
    {
        return static_cast<int8_t>(value - 'a' + 26);
    }

    if (value >= '0' && value <= '9')
    {
        return static_cast<int8_t>(value - '0' + 52);
    }

    if (value == '+')
    {
        return 62;
    }

    if (value == '/')
    {
        return 63;
    }

    return -1;
}

[[nodiscard]] inline bool decodeBase64(std::string_view encoded, std::vector<uint8_t>& bytes, std::string& error)
{
    bytes.clear();

    uint32_t accumulator = 0;
    uint8_t bitCount = 0;
    bool seenPadding = false;
    uint8_t paddingCount = 0;

    for (const char rawCharacter : encoded)
    {
        if (rawCharacter == '=')
        {
            seenPadding = true;
            ++paddingCount;
            if (paddingCount > 2)
            {
                error = "Field 'colors' contains invalid base64 padding";
                return false;
            }
            continue;
        }

        const int8_t decodedValue = decodeBase64Character(rawCharacter);
        if (decodedValue < 0)
        {
            error = "Field 'colors' contains invalid base64 characters";
            return false;
        }

        if (seenPadding)
        {
            error = "Field 'colors' contains non-padding characters after '='";
            return false;
        }

        accumulator = (accumulator << 6U) | static_cast<uint32_t>(decodedValue);
        bitCount = static_cast<uint8_t>(bitCount + 6U);

        while (bitCount >= 8U)
        {
            bitCount = static_cast<uint8_t>(bitCount - 8U);
            bytes.push_back(static_cast<uint8_t>((accumulator >> bitCount) & 0xFFU));
        }
    }

    if (bitCount > 0U)
    {
        const uint32_t remainderMask = (1U << bitCount) - 1U;
        if ((accumulator & remainderMask) != 0U)
        {
            error = "Field 'colors' contains invalid trailing base64 bits";
            return false;
        }
    }

    return true;
}

[[nodiscard]] inline uint16_t expandDisplayColorComponent8(const uint8_t value)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(value) << 8U) | value);
}

[[nodiscard]] inline bool parseDisplayColorEncoding(std::string_view encoded, std::string& componentOrder,
                                                    uint8_t& componentBitDepth, std::string_view& payload,
                                                    std::string& error)
{
    const size_t separatorIndex = encoded.find(':');
    if (separatorIndex == std::string_view::npos)
    {
        error = "Field 'colors' must use the format <component-order><bit-depth>:<base64>";
        return false;
    }

    const std::string_view encoding = encoded.substr(0, separatorIndex);
    payload = encoded.substr(separatorIndex + 1U);

    if (encoding.size() < 2U)
    {
        error = "Field 'colors' must declare a component order and bit depth";
        return false;
    }

    componentBitDepth = 0;
    std::string_view componentOrderView;
    if (encoding.ends_with("16"))
    {
        componentBitDepth = 16;
        componentOrderView = encoding.substr(0, encoding.size() - 2U);
    }
    else if (encoding.back() == '8')
    {
        componentBitDepth = 8;
        componentOrderView = encoding.substr(0, encoding.size() - 1U);
    }
    else
    {
        error = "Field 'colors' bit depth must be 8 or 16";
        return false;
    }

    if (componentOrderView.empty())
    {
        error = "Field 'colors' component order cannot be empty";
        return false;
    }

    std::array<bool, 5> seenComponents = {false, false, false, false, false};
    componentOrder.clear();
    componentOrder.reserve(componentOrderView.size());

    for (const char rawComponent : componentOrderView)
    {
        const char component = static_cast<char>(std::tolower(static_cast<unsigned char>(rawComponent)));
        if (!isDisplayColorComponent(component))
        {
            error = "Field 'colors' component order may only use r, g, b, c, and w";
            return false;
        }

        const size_t seenIndex = component == 'r'   ? 0U
                                 : component == 'g' ? 1U
                                 : component == 'b' ? 2U
                                 : component == 'c' ? 3U
                                                    : 4U;
        if (seenComponents[seenIndex])
        {
            error = "Field 'colors' component order cannot repeat components";
            return false;
        }

        seenComponents[seenIndex] = true;
        componentOrder.push_back(component);
    }

    return true;
}

[[nodiscard]] inline bool decodeDisplayColors(std::string_view encoded, std::vector<Color>& colors, std::string& error)
{
    std::string componentOrder;
    uint8_t componentBitDepth = 0;
    std::string_view payload;
    if (!parseDisplayColorEncoding(encoded, componentOrder, componentBitDepth, payload, error))
    {
        return false;
    }

    std::vector<uint8_t> bytes;
    if (!decodeBase64(payload, bytes, error))
    {
        return false;
    }

    const size_t bytesPerComponent = static_cast<size_t>(componentBitDepth / 8U);
    const size_t bytesPerColor = componentOrder.size() * bytesPerComponent;
    if (bytesPerColor == 0U)
    {
        error = "Field 'colors' component layout is invalid";
        return false;
    }

    if ((bytes.size() % bytesPerColor) != 0U)
    {
        error = "Field 'colors' payload length does not match the declared component layout";
        return false;
    }

    colors.clear();
    colors.reserve(bytes.size() / bytesPerColor);

    size_t byteIndex = 0;
    while (byteIndex < bytes.size())
    {
        Color color{};
        for (const char component : componentOrder)
        {
            const char storageComponent = displayColorStorageComponent(component);
            if (storageComponent == '\0')
            {
                error = "Field 'colors' component layout is invalid";
                return false;
            }

            uint16_t value = 0;
            if (componentBitDepth == 8)
            {
                value = expandDisplayColorComponent8(bytes[byteIndex]);
                ++byteIndex;
            }
            else
            {
                value = static_cast<uint16_t>((static_cast<uint16_t>(bytes[byteIndex]) << 8U) |
                                              static_cast<uint16_t>(bytes[byteIndex + 1U]));
                byteIndex += 2U;
            }

            color[storageComponent] = static_cast<Color::ComponentType>(value);
        }

        colors.push_back(color);
    }

    return true;
}

} // namespace RenderingControl::Detail

} // namespace PicoLED