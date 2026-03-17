#pragma once

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "colors/palette/Types.h"
#include "modules/fire/FireHotspotCodec.h"

namespace PicoLED::Fire
{

class FireChromaPalette : public ::lw::colors::palettes::IPalette<Color>
{
  public:
    using SettingsEntry = typename ::lw::colors::palettes::IPalette<Color>::SettingsEntry;
    using SettingsView = typename ::lw::colors::palettes::IPalette<Color>::SettingsView;
    using StopsView = typename ::lw::colors::palettes::IPalette<Color>::StopsView;

    static constexpr uint32_t TypeCode = 0x4643504Cu;
    static constexpr std::size_t DefaultStopCount = 16U;

    FireChromaPalette() : ::lw::colors::palettes::IPalette<Color>(TypeCode) { rebuild(); }

    [[nodiscard]] StopsView stops() const override { return StopsView(stops_.data(), stops_.size()); }

    void update(uint32_t step = 0) override
    {
        if (settings_.speed == 0U)
        {
            return;
        }

        const uint32_t effectiveStep = step == 0U ? 1U : step;
        const uint32_t scaledStep = 1U + ((effectiveStep * static_cast<uint32_t>(settings_.speed)) / 255U);
        phaseOffset_ = static_cast<uint8_t>(phaseOffset_ + static_cast<uint8_t>(scaledStep));
        rebuild();
    }

    void updateSettings(SettingsView settings) override
    {
        bool changed = false;

        for (const SettingsEntry& setting : settings)
        {
            const std::string_view key =
                setting.first != nullptr ? std::string_view(setting.first) : std::string_view{};
            const std::string_view value =
                setting.second != nullptr ? std::string_view(setting.second) : std::string_view{};

            if (key == "stop_count")
            {
                const std::size_t parsed = parseSizeT(value, settings_.stopCount);
                const std::size_t normalized = std::max<std::size_t>(2U, parsed);
                changed = changed || normalized != settings_.stopCount;
                settings_.stopCount = normalized;
                continue;
            }

            if (key == CoolingParameterId)
            {
                const uint8_t parsed = sanitizeByteParameter(parseInt(value, settings_.cooling));
                changed = changed || parsed != settings_.cooling;
                settings_.cooling = parsed;
                continue;
            }

            if (key == SparkingParameterId)
            {
                const uint8_t parsed = sanitizeByteParameter(parseInt(value, settings_.sparking));
                changed = changed || parsed != settings_.sparking;
                settings_.sparking = parsed;
                continue;
            }

            if (key == SpeedParameterId)
            {
                const uint8_t parsed = sanitizeByteParameter(parseInt(value, settings_.speed));
                changed = changed || parsed != settings_.speed;
                settings_.speed = parsed;
                continue;
            }

            if (key == HotspotThresholdParameterId)
            {
                const uint8_t parsed = sanitizeByteParameter(parseInt(value, settings_.hotspotThreshold));
                changed = changed || parsed != settings_.hotspotThreshold;
                settings_.hotspotThreshold = parsed;
            }
        }

        if (changed)
        {
            rebuild();
        }
    }

    void syncTo(::lw::colors::palettes::IPalette<Color>* that) override
    {
        if (that == nullptr || that->typeCode() != TypeCode)
        {
            return;
        }

        FireChromaPalette* target = static_cast<FireChromaPalette*>(that);
        target->settings_ = settings_;
        target->phaseOffset_ = phaseOffset_;
        target->stops_ = stops_;
    }

  private:
    struct Settings
    {
        std::size_t stopCount = DefaultStopCount;
        uint8_t cooling = Fire::DefaultCooling;
        uint8_t sparking = Fire::DefaultSparking;
        uint8_t speed = Fire::DefaultSpeed;
        uint8_t hotspotThreshold = Fire::DefaultHotspotThreshold;
    };

    [[nodiscard]] static uint32_t hash32(uint32_t value)
    {
        value += 0x9E3779B9u;
        value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
        value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
        return value ^ (value >> 16U);
    }

    [[nodiscard]] static int32_t parseInt(const std::string_view value, const int32_t fallback)
    {
        int32_t parsed = 0;
        const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
        if (result.ec != std::errc{} || result.ptr != value.data() + value.size())
        {
            return fallback;
        }

        return parsed;
    }

    [[nodiscard]] static std::size_t parseSizeT(const std::string_view value, const std::size_t fallback)
    {
        uint32_t parsed = 0;
        const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
        if (result.ec != std::errc{} || result.ptr != value.data() + value.size())
        {
            return fallback;
        }

        return static_cast<std::size_t>(parsed);
    }

    [[nodiscard]] uint8_t computeStopHeat(const std::size_t stopIndex) const
    {
        if (settings_.stopCount <= 1U)
        {
            return 255U;
        }

        const uint32_t baseHeat = static_cast<uint32_t>((stopIndex * 255U) / (settings_.stopCount - 1U));
        if (baseHeat <= settings_.cooling)
        {
            return 0U;
        }

        const uint8_t cooledHeat = static_cast<uint8_t>(baseHeat - settings_.cooling);
        const uint32_t flareSeed = hash32(static_cast<uint32_t>(stopIndex) * 0x27D4EB2Du ^ phaseOffset_ ^ TypeCode);
        const uint8_t flare =
            static_cast<uint8_t>((static_cast<uint32_t>(flareSeed >> 24U) * settings_.sparking) / 255U);
        const uint16_t heated = static_cast<uint16_t>(cooledHeat) + static_cast<uint16_t>(flare / 4U);
        return static_cast<uint8_t>(std::min<uint16_t>(255U, heated));
    }

    [[nodiscard]] static Color makeColorFromHeat(const uint8_t heat, const uint8_t hotspotThreshold)
    {
        uint8_t red = 0U;
        uint8_t green = 0U;
        uint8_t blue = 0U;
        uint8_t warmWhite = 0U;

        if (heat <= 85U)
        {
            red = static_cast<uint8_t>(heat * 3U);
        }
        else if (heat <= 170U)
        {
            red = 255U;
            green = static_cast<uint8_t>((heat - 85U) * 3U);
        }
        else
        {
            red = 255U;
            green = 255U;
            warmWhite = static_cast<uint8_t>((heat - 170U) * 3U);
            blue = static_cast<uint8_t>(warmWhite / 4U);
        }

        Color visibleColor{};
        visibleColor['R'] = static_cast<Color::ComponentType>(red * 257U);
        visibleColor['G'] = static_cast<Color::ComponentType>(green * 257U);
        visibleColor['B'] = static_cast<Color::ComponentType>(blue * 257U);
        visibleColor['W'] = static_cast<Color::ComponentType>(warmWhite * 257U);
        return writeEncodedHotspot(visibleColor, encodeHotspotLevelFromHeat(heat, hotspotThreshold));
    }

    void rebuild()
    {
        stops_.resize(std::max<std::size_t>(2U, settings_.stopCount));

        for (std::size_t index = 0; index < stops_.size(); ++index)
        {
            const uint8_t stopIndex =
                stops_.size() <= 1U ? 255U : static_cast<uint8_t>((index * 255U) / (stops_.size() - 1U));
            const uint8_t heat = computeStopHeat(index);
            stops_[index] = ::lw::colors::palettes::PaletteStop<Color>{
                stopIndex,
                makeColorFromHeat(heat, settings_.hotspotThreshold),
            };
        }
    }

    Settings settings_{};
    uint8_t phaseOffset_ = 0U;
    std::vector<::lw::colors::palettes::PaletteStop<Color>> stops_{};
};

} // namespace PicoLED::Fire
