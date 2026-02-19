#pragma once
#include <Arduino.h>
#include <string_view>

namespace PicoLED
{

    namespace Hashes
    {
        constexpr uint32_t djb2_32(std::string_view sv)
        {
            uint32_t hash = 5381;
            for (char c : sv)
            {
                hash = ((hash << 5) + hash) + static_cast<uint32_t>(static_cast<unsigned char>(c)); // hash * 33 + c
            }
            return hash;
        }
        constexpr uint32_t fnv1_32(std::string_view sv)
        {
            uint32_t hash = 2166136261u;
            for (char c : sv)
            {
                hash ^= static_cast<uint32_t>(static_cast<unsigned char>(c));
                hash *= 16777619u;
            }
            return hash;
        }

        constexpr uint16_t djb2_16(std::string_view sv)
        {
            uint16_t hash = 5381;
            for (char c : sv)
            {
                hash = ((hash << 5) + hash) + static_cast<uint16_t>(static_cast<unsigned char>(c));
            }
            return hash;
        }

        constexpr uint16_t fnv1_16(std::string_view sv)
        {
            uint16_t hash = 2166136261u & 0xFFFFu;
            for (char c : sv)
            {
                hash ^= static_cast<uint16_t>(static_cast<unsigned char>(c));
                hash *= 16777619u;
            }
            return hash;
        }
    }

} // namespace PicoLED