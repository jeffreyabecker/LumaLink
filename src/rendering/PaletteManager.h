#pragma once
#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>
#include <vector>
#include "kernel/ConfigurationManager.h"
#include "rendering/Palette.h"

namespace PicoLED
{

    struct PaletteEntry
    {
        String id;
        Palette palette;
    };

    class PaletteManager
    {
    public:
        explicit PaletteManager(ConfigurationManager &configManager);

        bool begin();

        [[nodiscard]] bool registerPalette(const char *id, const Palette &palette);
        [[nodiscard]] bool unregisterPalette(const char *id);
        void clear();

        [[nodiscard]] const Palette *find(const char *id) const;
        [[nodiscard]] const Palette &defaultPalette() const;
        [[nodiscard]] bool setDefault(const char *id);

        [[nodiscard]] size_t count() const;
        [[nodiscard]] const std::vector<PaletteEntry> &all() const;

    private:
        [[nodiscard]] int32_t indexOf(const char *id) const;
        void loadFromConfig();
        bool persistToConfig();

        ConfigurationManager &configManager_;
        std::vector<PaletteEntry> palettes_;
        size_t defaultIndex_ = 0;
        bool initialized_ = false;
    };

} // namespace PicoLED
