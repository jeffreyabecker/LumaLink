#include "kernel/PaletteCatalogStore.h"

#include <algorithm>

#include "colors/palette/Generators.h"
#include "colors/palette/Sampling.h"

namespace PicoLED
{

namespace
{
static constexpr std::string_view DefaultFallbackPaletteStops = "0,000000|255,FFFFFF";

[[nodiscard]] bool isAsciiDigit(const char value)
{
    return value >= '0' && value <= '9';
}

[[nodiscard]] bool isAsciiLower(const char value)
{
    return value >= 'a' && value <= 'z';
}

[[nodiscard]] bool isPaletteIdSeparator(const char value)
{
    return value == '-' || value == '.';
}

[[nodiscard]] bool isValidPaletteId(const std::string_view id)
{
    if (id.empty())
    {
        return false;
    }

    bool previousDash = false;
    for (std::size_t index = 0; index < id.size(); ++index)
    {
        const char current = id[index];
        if (isPaletteIdSeparator(current))
        {
            if (index == 0 || index + 1 == id.size() || previousDash)
            {
                return false;
            }

            previousDash = true;
            continue;
        }

        if (!isAsciiLower(current) && !isAsciiDigit(current))
        {
            return false;
        }

        previousDash = false;
    }

    return true;
}

[[nodiscard]] RuntimePaletteHandle buildStopPalette(const std::string_view stops)
{
    return ::lw::colors::palettes::Palette<Color>::parseDynamic(std::string(stops).c_str());
}

[[nodiscard]] RuntimePaletteHandle buildDefaultPalette()
{
    return buildStopPalette(DefaultFallbackPaletteStops);
}

[[nodiscard]] RuntimePaletteFactory makeRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle {
        auto palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeTemporalRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle {
        auto palette = std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomSmoothPaletteFactory()
{
    return []() -> RuntimePaletteHandle {
        auto palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomCyclePaletteFactory()
{
    return []() -> RuntimePaletteHandle {
        auto palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] bool paletteLess(const PaletteCatalogEntry& left, const PaletteCatalogEntry& right)
{
    if (left.displayName != right.displayName)
    {
        return left.displayName < right.displayName;
    }

    return left.id < right.id;
}

void sortPalettes(std::vector<PaletteCatalogEntry>& palettes)
{
    std::sort(palettes.begin(), palettes.end(), paletteLess);
}

} // namespace

PaletteCatalogStore::PaletteCatalogStore() = default;

PaletteCatalogStore::~PaletteCatalogStore() = default;

bool PaletteCatalogStore::begin()
{
    if (initialized_)
    {
        return true;
    }

    palettes_.clear();
    paletteFactoryById_.clear();

    if (!registerPaletteInternal("lw.random-cycle", "Random Cycle", makeRandomCyclePaletteFactory()) ||
        !registerPaletteInternal("lw.random-smooth", "Random Smooth", makeRandomSmoothPaletteFactory()) ||
        !registerPaletteInternal("lw.rainbow", "Rainbow", makeRainbowPaletteFactory()) ||
        !registerPaletteInternal("lw.temporal-rainbow", "Temporal Rainbow", makeTemporalRainbowPaletteFactory()))
    {
        return false;
    }

    catalogVersion_ = 1;
    initialized_ = true;
    return true;
}

bool PaletteCatalogStore::ready() const
{
    return initialized_;
}

std::span<const PaletteCatalogEntry> PaletteCatalogStore::palettes() const
{
    return std::span<const PaletteCatalogEntry>(palettes_.data(), palettes_.size());
}

uint64_t PaletteCatalogStore::catalogVersion() const
{
    return catalogVersion_;
}

RuntimePaletteHandle PaletteCatalogStore::createRegisteredPalette(const std::string_view paletteId) const
{
    const auto iterator = paletteFactoryById_.find(std::string(paletteId));
    if (iterator == paletteFactoryById_.end())
    {
        return nullptr;
    }

    if (!iterator->second)
    {
        return nullptr;
    }

    return iterator->second();
}

RuntimePaletteHandle PaletteCatalogStore::createPalette(const std::string_view source) const
{
    if (source.empty())
    {
        return buildDefaultPalette();
    }

    if (paletteSourceLooksLikeStops(source))
    {
        RuntimePaletteHandle palette = buildStopPalette(source);
        return palette != nullptr ? std::move(palette) : buildDefaultPalette();
    }

    RuntimePaletteHandle palette = createRegisteredPalette(source);
    if (palette != nullptr)
    {
        return palette;
    }

    return buildDefaultPalette();
}

bool PaletteCatalogStore::registerPalette(std::string id, std::string displayName, RuntimePaletteFactory factory)
{
    if (!initialized_)
    {
        return false;
    }

    if (!registerPaletteInternal(std::move(id), std::move(displayName), std::move(factory)))
    {
        return false;
    }

    ++catalogVersion_;
    return true;
}

bool PaletteCatalogStore::registerPaletteInternal(std::string id, std::string displayName,
                                                  RuntimePaletteFactory factory)
{
    if (id.empty() || displayName.empty() || !isValidPaletteId(id) || !factory)
    {
        return false;
    }

    if (factory() == nullptr)
    {
        return false;
    }

    for (const PaletteCatalogEntry& existing : palettes_)
    {
        if (existing.id == id)
        {
            return false;
        }
    }

    PaletteCatalogEntry palette;
    palette.id = std::move(id);
    palette.displayName = std::move(displayName);

    const std::string paletteId = palette.id;
    palettes_.push_back(std::move(palette));
    sortPalettes(palettes_);
    paletteFactoryById_[paletteId] = std::move(factory);
    return true;
}

} // namespace PicoLED