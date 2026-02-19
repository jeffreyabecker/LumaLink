#pragma once

#include <Arduino.h>

#include <stddef.h>
#include <stdint.h>

#include <initializer_list>
#include <span>
#include <vector>

#include "rendering/Color.h"

namespace PicoLED
{

    struct PaletteStop
    {
        uint8_t position = 0;
        Color color{};

        bool operator==(const PaletteStop &other) const = default;
        bool operator!=(const PaletteStop &other) const = default;
    };

    class Palette
    {
    public:
        Palette() = default;
        Palette(std::initializer_list<PaletteStop> stops);

        void addStop(uint8_t position, Color color);
        void addStop(PaletteStop stop);
        void clear();

        [[nodiscard]] bool empty() const;
        [[nodiscard]] size_t size() const;
        [[nodiscard]] std::span<const PaletteStop> stops() const;

        [[nodiscard]] Color sample(uint8_t position, bool wrap = true) const;

        [[nodiscard]] String toString() const;
        [[nodiscard]] static Palette load(const char *data);
        void update(const char *data);

    private:
        void sortStops();

        std::vector<PaletteStop> stops_;
    };

} // namespace PicoLED
