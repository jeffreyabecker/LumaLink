#pragma once

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "render/PaletteDomainCompat.h"
#include "colors/palette/Types.h"
#include "modules/fire/firmware/FireHotspotCodec.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink::fire
{

class FireHeatFieldPalette : public ::lw::colors::palettes::IPalette<lw::Color>
{
  public:
    using SettingsEntry = typename ::lw::colors::palettes::IPalette<lw::Color>::SettingsEntry;
    using SettingsView = typename ::lw::colors::palettes::IPalette<lw::Color>::SettingsView;
    using StopsView = typename ::lw::colors::palettes::IPalette<lw::Color>::StopsView;

    static constexpr uint32_t TypeCode = 0x4643504Cu;
    static constexpr std::size_t DefaultPaletteResolution = 64U;

    FireHeatFieldPalette() : ::lw::colors::palettes::IPalette<lw::Color>(TypeCode) { rebuild(); }

    [[nodiscard]] StopsView stops() const override { return StopsView(stops_.data(), stops_.size()); }

    void update(uint32_t step = 0) override
    {
        if (settings_.phaseRate == 0U)
        {
            return;
        }

        // The fire heat-field palette does not interpret phase rate as flame travel distance.
        // It advances the internal heat-field and hot-core convection phase used to
        // shape the ember-to-white-fire profile over time.
        phaseOffset_ = static_cast<uint8_t>(phaseOffset_ + static_cast<uint8_t>(computePhaseAdvance(step)));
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

            if (key == PaletteResolutionParameterId)
            {
                const std::size_t parsed = parseSizeT(value, settings_.paletteResolution);
                const std::size_t normalized = std::max<std::size_t>(2U, parsed);
                changed = changed || normalized != settings_.paletteResolution;
                settings_.paletteResolution = normalized;
                continue;
            }

            if (key == CoolingBiasParameterId)
            {
                const uint8_t parsed = sanitizeByteParameter(parseInt(value, settings_.coolingBias));
                changed = changed || parsed != settings_.coolingBias;
                settings_.coolingBias = parsed;
                continue;
            }

            if (key == FlareIntensityParameterId)
            {
                const uint8_t parsed = sanitizeByteParameter(parseInt(value, settings_.flareIntensity));
                changed = changed || parsed != settings_.flareIntensity;
                settings_.flareIntensity = parsed;
                continue;
            }

            if (key == PhaseRateParameterId)
            {
                const uint8_t parsed = sanitizeByteParameter(parseInt(value, settings_.phaseRate));
                changed = changed || parsed != settings_.phaseRate;
                settings_.phaseRate = parsed;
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

    void syncTo(::lw::colors::palettes::IPalette<lw::Color>* that) override
    {
        if (that == nullptr || that->typeCode() != TypeCode)
        {
            return;
        }

        FireHeatFieldPalette* target = static_cast<FireHeatFieldPalette*>(that);
        target->settings_ = settings_;
        target->phaseOffset_ = phaseOffset_;
        target->stops_ = stops_;
    }

  private:
    struct Settings
    {
        std::size_t paletteResolution = DefaultPaletteResolution;
        uint8_t coolingBias = fire::DefaultCoolingBias;
        uint8_t flareIntensity = fire::DefaultFlareIntensity;
        uint8_t phaseRate =
            fire::DefaultPhaseRate; // Phase-advance rate for heat-field evolution; 0 freezes the current pattern.
        uint8_t hotspotThreshold = fire::DefaultHotspotThreshold;
    };

    [[nodiscard]] uint32_t computePhaseAdvance(const uint32_t updateStep) const
    {
        const uint32_t updateTicks = updateStep == 0U ? 1U : updateStep;
        return 1U + lumalink::render::effects_helper::computeRateIncrement(
                        updateTicks, lumalink::render::effects_helper::rateFromWholeUnits(
                                         static_cast<int32_t>(settings_.phaseRate))) /
                        255U;
    }

    [[nodiscard]] std::size_t computeSimulationPassCount() const
    {
        return std::max<std::size_t>(2U, settings_.paletteResolution / 6U);
    }

    [[nodiscard]] std::size_t computeHotCoreZoneSize() const
    {
        return std::max<std::size_t>(3U, settings_.paletteResolution / 4U);
    }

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

    [[nodiscard]] uint8_t computeBaseHeat(const std::size_t stopIndex) const
    {
        if (settings_.paletteResolution <= 1U)
        {
            return 255U;
        }

        return static_cast<uint8_t>((stopIndex * 255U) / (settings_.paletteResolution - 1U));
    }

    void applyCoolingBias(std::vector<uint8_t>& heatProfile, const std::size_t passIndex) const
    {
        if (heatProfile.empty())
        {
            return;
        }

        const std::size_t lastIndex = heatProfile.size() - 1U;
        for (std::size_t index = 0; index < heatProfile.size(); ++index)
        {
            const uint32_t coolingSeed =
                hash32(static_cast<uint32_t>(TypeCode) ^ static_cast<uint32_t>(phaseOffset_) << 24U ^
                       static_cast<uint32_t>(passIndex * 0x45D9F3Bu) ^ static_cast<uint32_t>(index * 0x27D4EB2Du));
            const uint32_t structuralLoss = lastIndex == 0U
                                                ? 0U
                                                : (static_cast<uint32_t>(lastIndex - index) * settings_.coolingBias) /
                                                      static_cast<uint32_t>(lastIndex);
            const uint32_t stochasticLoss =
                (static_cast<uint32_t>(coolingSeed >> 24U) * settings_.coolingBias) / (255U * 2U);
            const uint32_t totalLoss = structuralLoss / 2U + stochasticLoss;
            heatProfile[index] = static_cast<uint8_t>(
                totalLoss >= heatProfile[index] ? 0U : static_cast<uint32_t>(heatProfile[index]) - totalLoss);
        }
    }

    void advectHeatTowardCoolEnd(std::vector<uint8_t>& heatProfile) const
    {
        if (heatProfile.size() < 2U)
        {
            return;
        }

        std::vector<uint8_t> source = heatProfile;
        const uint32_t carryLoss = 4U + (static_cast<uint32_t>(settings_.coolingBias) / 16U);

        for (std::size_t index = 0; index + 1U < heatProfile.size(); ++index)
        {
            const uint32_t hotter = source[index + 1U];
            const uint32_t hottestNeighbor = index + 2U < source.size() ? source[index + 2U] : hotter;
            const uint32_t carriedHeat = ((hotter * 2U) + hottestNeighbor) / 3U;
            const uint32_t transported = carriedHeat > carryLoss ? carriedHeat - carryLoss : 0U;
            heatProfile[index] = static_cast<uint8_t>(std::max<uint32_t>(source[index], transported));
        }
    }

    void injectHotCoreFlares(std::vector<uint8_t>& heatProfile, const std::size_t passIndex) const
    {
        if (heatProfile.empty())
        {
            return;
        }

        const std::size_t hotCoreZoneSize = std::min(heatProfile.size(), computeHotCoreZoneSize());
        const std::size_t hotCoreStart = heatProfile.size() - hotCoreZoneSize;
        for (std::size_t index = hotCoreStart; index < heatProfile.size(); ++index)
        {
            const uint32_t flareSeed =
                hash32(static_cast<uint32_t>(TypeCode ^ 0x7F4A7C15u) ^ static_cast<uint32_t>(phaseOffset_) << 16U ^
                       static_cast<uint32_t>(passIndex * 0x9E3779B9u) ^ static_cast<uint32_t>(index * 0x85EBCA6Bu));
            const uint8_t trigger = static_cast<uint8_t>(flareSeed >> 24U);
            const uint32_t zoneOffset = static_cast<uint32_t>((index - hotCoreStart) + 1U);
            const uint32_t triggerThreshold =
                (static_cast<uint32_t>(settings_.flareIntensity) * zoneOffset) / hotCoreZoneSize;
            if (trigger > triggerThreshold)
            {
                continue;
            }

            const uint32_t remainingHeadroom = 255U - static_cast<uint32_t>(heatProfile[index]);
            const uint32_t flareBoost =
                8U +
                ((remainingHeadroom * static_cast<uint32_t>((flareSeed >> 8U) & 0xFFU) * settings_.flareIntensity) /
                 (255U * 255U));
            const uint32_t heated = static_cast<uint32_t>(heatProfile[index]) + flareBoost;
            heatProfile[index] = static_cast<uint8_t>(std::min<uint32_t>(255U, heated));
        }
    }

    void applyPhaseConvectionWarp(std::vector<uint8_t>& heatProfile) const
    {
        if (heatProfile.size() < 3U)
        {
            return;
        }

        const std::size_t convectionStart = heatProfile.size() / 3U;
        const std::size_t lastIndex = heatProfile.size() - 1U;
        for (std::size_t index = convectionStart; index < lastIndex; ++index)
        {
            const uint32_t convectionSeed =
                hash32(static_cast<uint32_t>(TypeCode ^ 0xC2B2AE35u) ^ static_cast<uint32_t>(phaseOffset_) << 20U ^
                       static_cast<uint32_t>(index * 0x9E3779B9u));
            const uint32_t regionWeight =
                (static_cast<uint32_t>(index - convectionStart + 1U) * 255U) / (lastIndex - convectionStart + 1U);
            const uint32_t remainingHeadroom = 255U - static_cast<uint32_t>(heatProfile[index]);
            const uint32_t warpBoost = (remainingHeadroom * regionWeight *
                                        static_cast<uint32_t>(convectionSeed >> 24U) * settings_.flareIntensity) /
                                       (255U * 255U * 3U);
            const uint32_t heated = static_cast<uint32_t>(heatProfile[index]) + warpBoost;
            heatProfile[index] = static_cast<uint8_t>(std::min<uint32_t>(255U, heated));
        }
    }

    void applyPhaseDriftSignature(std::vector<uint8_t>& heatProfile) const
    {
        if (heatProfile.size() < 4U)
        {
            return;
        }

        const std::size_t driftStart = heatProfile.size() / 4U;
        const std::size_t lastIndex = heatProfile.size() - 1U;
        for (std::size_t index = driftStart; index < lastIndex; ++index)
        {
            const uint32_t driftSeed =
                hash32(static_cast<uint32_t>(TypeCode ^ 0xA24BAED4u) ^ static_cast<uint32_t>(phaseOffset_) << 12U ^
                       static_cast<uint32_t>(index * 0x27D4EB2Du));
            const uint32_t phaseLift = (static_cast<uint32_t>(driftSeed >> 24U) * settings_.phaseRate) / (255U * 6U);
            const uint32_t remainingHeadroom = 255U - static_cast<uint32_t>(heatProfile[index]);
            const uint32_t heated = static_cast<uint32_t>(heatProfile[index]) + std::min(phaseLift, remainingHeadroom);
            heatProfile[index] = static_cast<uint8_t>(std::min<uint32_t>(255U, heated));
        }
    }

    void enforceMonotonicHeatProfile(std::vector<uint8_t>& heatProfile) const
    {
        if (heatProfile.empty())
        {
            return;
        }

        heatProfile.front() = 0U;
        for (std::size_t index = 1; index < heatProfile.size(); ++index)
        {
            heatProfile[index] = std::max<uint8_t>(heatProfile[index], heatProfile[index - 1U]);
        }

        heatProfile.back() = 255U;
    }

    [[nodiscard]] std::vector<uint8_t> buildHeatProfile() const
    {
        std::vector<uint8_t> heatProfile(std::max<std::size_t>(2U, settings_.paletteResolution), 0U);
        for (std::size_t index = 0; index < heatProfile.size(); ++index)
        {
            heatProfile[index] = computeBaseHeat(index);
        }

        // Build a deterministic heat-field-inspired palette profile rather than a
        // simple linear ramp with uncorrelated per-stop noise.
        const std::size_t simulationPassCount = computeSimulationPassCount();
        for (std::size_t passIndex = 0; passIndex < simulationPassCount; ++passIndex)
        {
            applyCoolingBias(heatProfile, passIndex);
            advectHeatTowardCoolEnd(heatProfile);
            injectHotCoreFlares(heatProfile, passIndex);
        }

        applyPhaseConvectionWarp(heatProfile);
        applyPhaseDriftSignature(heatProfile);
        enforceMonotonicHeatProfile(heatProfile);
        return heatProfile;
    }

    [[nodiscard]] lw::Color makeColorFromHeat(const uint8_t heat, const uint8_t hotspotThreshold,
                                              const std::size_t stopIndex) const
    {
        uint8_t red = 0U;
        uint8_t green = 0U;
        uint8_t blue = 0U;
        uint8_t warmWhite = 0U;
        const uint32_t chromaSeed =
            hash32(static_cast<uint32_t>(TypeCode ^ 0x165667B1u) ^ static_cast<uint32_t>(phaseOffset_) << 10U ^
                   static_cast<uint32_t>(stopIndex * 0x9E3779B9u));
        const uint8_t chromaLift =
            static_cast<uint8_t>((static_cast<uint32_t>(chromaSeed >> 24U) * settings_.flareIntensity) / (255U * 4U));

        if (heat <= 85U)
        {
            red = static_cast<uint8_t>(heat * 3U);
        }
        else if (heat <= 170U)
        {
            red = 255U;
            green = static_cast<uint8_t>(std::min<uint16_t>(255U, ((heat - 85U) * 3U) + (chromaLift / 2U)));
        }
        else
        {
            red = 255U;
            green = 255U;
            warmWhite = static_cast<uint8_t>(std::min<uint16_t>(255U, ((heat - 170U) * 3U) + chromaLift));
            blue = static_cast<uint8_t>(std::min<uint16_t>(255U, (warmWhite / 5U) + ((chromaSeed >> 16U) & 0x0FU)));
        }

        lw::Color visibleColor{};
        visibleColor['R'] = static_cast<lw::Color::ComponentType>(red * 257U);
        visibleColor['G'] = static_cast<lw::Color::ComponentType>(green * 257U);
        visibleColor['B'] = static_cast<lw::Color::ComponentType>(blue * 257U);
        visibleColor['W'] = static_cast<lw::Color::ComponentType>(warmWhite * 257U);
        return writeEncodedHotspot(visibleColor, encodeHotspotLevelFromHeat(heat, hotspotThreshold));
    }

    void rebuild()
    {
        const std::vector<uint8_t> heatProfile = buildHeatProfile();
        stops_.resize(heatProfile.size());

        for (std::size_t index = 0; index < stops_.size(); ++index)
        {
            const RuntimePaletteIndex stopIndex =
                stops_.size() <= 1U
                    ? lumalink::PaletteDomainMaxIndex
                    : static_cast<RuntimePaletteIndex>(
                          (static_cast<uint64_t>(index) * static_cast<uint64_t>(lumalink::PaletteDomainMaxIndex)) /
                          static_cast<uint64_t>(stops_.size() - 1U));
            const uint8_t heat = heatProfile[index];
            stops_[index] = ::lw::colors::palettes::PaletteStop<lw::Color>{
                stopIndex,
                makeColorFromHeat(heat, settings_.hotspotThreshold, index),
            };
        }
    }

    Settings settings_{};
    uint8_t phaseOffset_ = 0U;
    std::vector<::lw::colors::palettes::PaletteStop<lw::Color>> stops_{};
};

} // namespace lumalink::fire