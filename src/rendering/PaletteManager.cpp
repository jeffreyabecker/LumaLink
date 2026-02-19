#include "rendering/PaletteManager.h"

namespace PicoLED
{

    namespace
    {

        static constexpr const char *PaletteModuleName = "palettes";
        static constexpr const char *PalettesObjectKey = "palettes";
        static constexpr const char *SingleWhiteId = "single_white";

        [[nodiscard]] static Palette makeSingleColorPalette(Color color)
        {
            return Palette({
                PaletteStop{ 0, color },
                PaletteStop{ 255, color },
            });
        }

    } // namespace

    PaletteManager::PaletteManager(ConfigurationManager &configManager)
        : configManager_(configManager)
    {
    }

    bool PaletteManager::begin()
    {
        loadFromConfig();
        initialized_ = true;
        return true;
    }

    bool PaletteManager::registerPalette(const char *id, const Palette &palette)
    {
        if ((id == nullptr) || (*id == '\0'))
        {
            return false;
        }

        const int32_t index = indexOf(id);
        if (index >= 0)
        {
            palettes_[static_cast<size_t>(index)].palette = palette;
            return persistToConfig();
        }

        palettes_.push_back(PaletteEntry{ String(id), palette });
        return persistToConfig();
    }

    bool PaletteManager::unregisterPalette(const char *id)
    {
        const int32_t index = indexOf(id);
        if (index < 0)
        {
            return false;
        }

        const size_t removeIndex = static_cast<size_t>(index);
        if (removeIndex == defaultIndex_)
        {
            return false;
        }

        palettes_.erase(palettes_.begin() + static_cast<std::vector<PaletteEntry>::difference_type>(removeIndex));
        if (defaultIndex_ > removeIndex)
        {
            --defaultIndex_;
        }

        if (defaultIndex_ >= palettes_.size())
        {
            defaultIndex_ = palettes_.empty() ? 0 : (palettes_.size() - 1);
        }

        return persistToConfig();
    }

    void PaletteManager::clear()
    {
        palettes_.clear();
        palettes_.push_back(PaletteEntry{ String(SingleWhiteId), makeSingleColorPalette(Color::white()) });
        defaultIndex_ = 0;
        persistToConfig();
    }

    const Palette *PaletteManager::find(const char *id) const
    {
        const int32_t index = indexOf(id);
        if (index < 0)
        {
            return nullptr;
        }

        return &palettes_[static_cast<size_t>(index)].palette;
    }

    const Palette &PaletteManager::defaultPalette() const
    {
        return palettes_[defaultIndex_].palette;
    }

    bool PaletteManager::setDefault(const char *id)
    {
        const int32_t index = indexOf(id);
        if (index < 0)
        {
            return false;
        }

        defaultIndex_ = static_cast<size_t>(index);
        return persistToConfig();
    }

    size_t PaletteManager::count() const
    {
        return palettes_.size();
    }

    const std::vector<PaletteEntry> &PaletteManager::all() const
    {
        return palettes_;
    }

    int32_t PaletteManager::indexOf(const char *id) const
    {
        if (id == nullptr)
        {
            return -1;
        }

        for (size_t i = 0; i < palettes_.size(); ++i)
        {
            if (palettes_[i].id == id)
            {
                return static_cast<int32_t>(i);
            }
        }

        return -1;
    }

    void PaletteManager::loadFromConfig()
    {
        palettes_.clear();
        defaultIndex_ = 0;
        bool needsPersist = false;

        JsonObject moduleConfig = configManager_.read(PaletteModuleName);
        JsonObjectConst palettesObject = moduleConfig[PalettesObjectKey].as<JsonObjectConst>();
        if (!palettesObject.isNull())
        {
            for (JsonPairConst entry : palettesObject)
            {
                const char *id = entry.key().c_str();
                if ((id == nullptr) || (id[0] == '\0'))
                {
                    continue;
                }

                const char *encodedStops = entry.value().as<const char *>();
                Palette palette = Palette::load(encodedStops);

                if (palette.empty())
                {
                    palette = makeSingleColorPalette(Color::white());
                    needsPersist = true;
                }

                palettes_.push_back(PaletteEntry{ String(id), palette });
            }
        }

        if (palettes_.empty())
        {
            palettes_.push_back(PaletteEntry{ String(SingleWhiteId), makeSingleColorPalette(Color::white()) });
            defaultIndex_ = 0;
            needsPersist = true;
        }

        const int32_t singleWhiteIndex = indexOf(SingleWhiteId);
        if (singleWhiteIndex < 0)
        {
            palettes_.push_back(PaletteEntry{ String(SingleWhiteId), makeSingleColorPalette(Color::white()) });
            defaultIndex_ = palettes_.size() - 1;
            needsPersist = true;
        }
        else
        {
            defaultIndex_ = static_cast<size_t>(singleWhiteIndex);
        }

        if (needsPersist)
        {
            persistToConfig();
        }
    }

    bool PaletteManager::persistToConfig()
    {
        JsonObject moduleConfig = configManager_.read(PaletteModuleName);
        JsonObject palettesObject = moduleConfig[PalettesObjectKey].to<JsonObject>();
        palettesObject.clear();

        for (const PaletteEntry &entry : palettes_)
        {
            palettesObject[entry.id] = entry.palette.toString();
        }

        return configManager_.write(PaletteModuleName, moduleConfig);
    }

} // namespace PicoLED
