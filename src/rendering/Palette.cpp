#include "rendering/Palette.h"

#include <algorithm>

namespace
{

    static int8_t decodeHexNibble(char c)
    {
        if ((c >= '0') && (c <= '9'))
        {
            return static_cast<int8_t>(c - '0');
        }

        if ((c >= 'a') && (c <= 'f'))
        {
            return static_cast<int8_t>(10 + (c - 'a'));
        }

        if ((c >= 'A') && (c <= 'F'))
        {
            return static_cast<int8_t>(10 + (c - 'A'));
        }

        return -1;
    }

    static bool decodeHexByte(const String &hex, size_t index, uint8_t &value)
    {
        if ((index + 1) >= static_cast<size_t>(hex.length()))
        {
            return false;
        }

        const int8_t hi = decodeHexNibble(hex.charAt(index));
        const int8_t lo = decodeHexNibble(hex.charAt(index + 1));
        if ((hi < 0) || (lo < 0))
        {
            return false;
        }

        value = static_cast<uint8_t>((hi << 4) | lo);
        return true;
    }

    static String encodeHexByte(uint8_t value)
    {
        static constexpr char HexDigits[] = "0123456789ABCDEF";

        String out;
        out += HexDigits[(value >> 4) & 0x0F];
        out += HexDigits[value & 0x0F];
        return out;
    }

    static String serializeColor(const PicoLED::Color &color)
    {
        String out;
        out.reserve(10);

        out += encodeHexByte(color.r);
        out += encodeHexByte(color.g);
        out += encodeHexByte(color.b);

        if ((color.coolWhite != 0) || (color.warmWhite != 0))
        {
            out += encodeHexByte(color.coolWhite);
        }

        if (color.warmWhite != 0)
        {
            out += encodeHexByte(color.warmWhite);
        }

        return out;
    }

    static PicoLED::Color deserializeColor(const char *encoded)
    {
        if (encoded == nullptr)
        {
            return PicoLED::Color::black();
        }

        String hex = encoded;
        if (hex.startsWith("#"))
        {
            hex.remove(0, 1);
        }

        const size_t len = static_cast<size_t>(hex.length());
        if ((len != 6) && (len != 8) && (len != 10))
        {
            return PicoLED::Color::black();
        }

        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t cw = 0;
        uint8_t ww = 0;

        if (!decodeHexByte(hex, 0, r) || !decodeHexByte(hex, 2, g) || !decodeHexByte(hex, 4, b))
        {
            return PicoLED::Color::black();
        }

        if ((len >= 8) && !decodeHexByte(hex, 6, cw))
        {
            return PicoLED::Color::black();
        }

        if ((len == 10) && !decodeHexByte(hex, 8, ww))
        {
            return PicoLED::Color::black();
        }

        return PicoLED::Color(r, g, b, cw, ww);
    }

    static bool parseStopValue(const String &text, uint8_t &value)
    {
        if (text.length() == 0)
        {
            return false;
        }

        uint16_t parsed = 0;
        for (size_t i = 0; i < static_cast<size_t>(text.length()); ++i)
        {
            const char c = text.charAt(static_cast<unsigned int>(i));
            if ((c < '0') || (c > '9'))
            {
                return false;
            }

            parsed = static_cast<uint16_t>((parsed * 10) + static_cast<uint16_t>(c - '0'));
            if (parsed > 255)
            {
                return false;
            }
        }

        value = static_cast<uint8_t>(parsed);
        return true;
    }

} // namespace

namespace PicoLED
{

    Palette::Palette(std::initializer_list<PaletteStop> stops)
        : stops_(stops)
    {
        sortStops();
    }

    void Palette::addStop(uint8_t position, Color color)
    {
        addStop(PaletteStop{ position, color });
    }

    void Palette::addStop(PaletteStop stop)
    {
        stops_.push_back(stop);
        sortStops();
    }

    void Palette::clear()
    {
        stops_.clear();
    }

    bool Palette::empty() const
    {
        return stops_.empty();
    }

    size_t Palette::size() const
    {
        return stops_.size();
    }

    std::span<const PaletteStop> Palette::stops() const
    {
        return stops_;
    }

    Color Palette::sample(uint8_t position, bool wrap) const
    {
        if (stops_.empty())
        {
            return Color::black();
        }

        if (stops_.size() == 1)
        {
            return stops_.front().color;
        }

        auto upper = std::lower_bound(
            stops_.begin(),
            stops_.end(),
            position,
            [](const PaletteStop &stop, uint8_t value)
            {
                return stop.position < value;
            });

        if (upper == stops_.begin())
        {
            return upper->color;
        }

        if (upper == stops_.end())
        {
            const PaletteStop &last = stops_.back();
            if (!wrap)
            {
                return last.color;
            }

            const PaletteStop &first = stops_.front();
            const uint16_t range = static_cast<uint16_t>(255 - last.position) + static_cast<uint16_t>(first.position) + 1;
            if (range == 0)
            {
                return last.color;
            }

            const uint16_t delta = static_cast<uint16_t>(position) - static_cast<uint16_t>(last.position);
            const uint8_t amount = static_cast<uint8_t>((delta * 255) / range);
            return last.color.blend(first.color, amount);
        }

        const PaletteStop &rhs = *upper;
        const PaletteStop &lhs = *(upper - 1);
        const uint16_t range = static_cast<uint16_t>(rhs.position) - static_cast<uint16_t>(lhs.position);
        if (range == 0)
        {
            return rhs.color;
        }

        const uint16_t delta = static_cast<uint16_t>(position) - static_cast<uint16_t>(lhs.position);
        const uint8_t amount = static_cast<uint8_t>((delta * 255) / range);
        return lhs.color.blend(rhs.color, amount);
    }

    String Palette::toString() const
    {
        if (stops_.empty())
        {
            return String("0,000000");
        }

        String out;

        out += "0,";
        out += serializeColor(stops_.front().color);

        for (size_t i = 1; i < stops_.size(); ++i)
        {
            out += "|";
            out += String(stops_[i].position);
            out += ",";
            out += serializeColor(stops_[i].color);
        }

        return out;
    }

    Palette Palette::load(const char *data)
    {
        Palette palette;
        palette.update(data);
        return palette;
    }

    void Palette::update(const char *data)
    {
        stops_.clear();

        if (data == nullptr)
        {
            return;
        }

        String text = data;
        if (text.length() == 0)
        {
            return;
        }

        std::vector<PaletteStop> parsedStops;
        const int textLength = static_cast<int>(text.length());

        int start = 0;
        while (start <= textLength)
        {
            int end = text.indexOf('|', start);
            if (end < 0)
            {
                end = textLength;
            }

            String token = text.substring(start, end);
            token.trim();

            if (token.length() > 0)
            {
                const int commaIndex = token.indexOf(',');
                const int tokenLength = static_cast<int>(token.length());
                if ((commaIndex > 0) && (commaIndex < (tokenLength - 1)))
                {
                    String stopText = token.substring(0, commaIndex);
                    String colorText = token.substring(commaIndex + 1);
                    stopText.trim();
                    colorText.trim();

                    uint8_t stopValue = 0;
                    if (parseStopValue(stopText, stopValue))
                    {
                        parsedStops.push_back(PaletteStop{
                            stopValue,
                            deserializeColor(colorText.c_str()),
                        });
                    }
                }
            }

            if (end >= textLength)
            {
                break;
            }

            start = end + 1;
        }

        if (parsedStops.empty())
        {
            return;
        }

        std::sort(
            parsedStops.begin(),
            parsedStops.end(),
            [](const PaletteStop &lhs, const PaletteStop &rhs)
            {
                return lhs.position < rhs.position;
            });

        parsedStops.front().position = 0;

        for (const PaletteStop &stop : parsedStops)
        {
            stops_.push_back(stop);
        }
    }

    void Palette::sortStops()
    {
        std::sort(
            stops_.begin(),
            stops_.end(),
            [](const PaletteStop &lhs, const PaletteStop &rhs)
            {
                return lhs.position < rhs.position;
            });

        if (!stops_.empty())
        {
            stops_.front().position = 0;
        }
    }

} // namespace PicoLED
