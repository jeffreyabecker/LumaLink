#pragma once

#include <functional>
#include <map>
#include <string_view>
#include <tuple>
#include <utility>

#include "render/effects/ApplySettings.h"

namespace PicoLED::Render::EffectsHelper
{

template <typename TSettings>
using ParameterApplicator = std::function<void(const EffectParameterValue&, EffectRenderingContext&, TSettings&)>;

template <typename TSettings> using ParameterApplicatorMap = std::map<std::string_view, ParameterApplicator<TSettings>>;

template <typename TValue>
using ValueParser = std::function<std::tuple<bool, TValue>(const EffectParameterValue&, EffectRenderingContext&)>;

template <typename TSettings> class ParameterApplicatorBuilder
{
  private:
    ParameterApplicatorMap<TSettings> applicators_{};

  public:
    ParameterApplicatorBuilder() = default;

    template <typename TValue, typename TSetter>
    ParameterApplicatorBuilder& addParsedValue(const std::string_view parameterId, const ValueParser<TValue> parser,
                                               TSetter setter)
    {
        applicators_.emplace(parameterId,
                             [parser = std::move(parser), setter = std::move(setter)](const EffectParameterValue& value,
                                                                                      EffectRenderingContext& context,
                                                                                      TSettings& settings)
                             {
                                 const auto [parsed, parsedValue] = parser(value, context);
                                 if (parsed)
                                 {
                                     setter(settings, parsedValue);
                                 }
                             });
        return *this;
    }

    template <typename TSetter>
    ParameterApplicatorBuilder& addRateValue(const std::string_view parameterId, TSetter setter)
    {
        return addParsedValue<rendering_rate_t>(parameterId, &readRateValue, std::move(setter));
    }

    template <typename TSetter>
    ParameterApplicatorBuilder& addUnitIntervalValue(const std::string_view parameterId, TSetter setter)
    {
        return addParsedValue<uint16_t>(parameterId, &readUnitIntervalValue, std::move(setter));
    }

    template <typename TSetter>
    ParameterApplicatorBuilder& addWaveformFractionValue(const std::string_view parameterId, TSetter setter)
    {
        return addParsedValue<uint16_t>(parameterId, &readWaveformFractionValue, std::move(setter));
    }

    template <typename TSetter>
    ParameterApplicatorBuilder& addBoolValue(const std::string_view parameterId, TSetter setter)
    {
        return addParsedValue<bool>(parameterId, &readBoolValue, std::move(setter));
    }

    template <typename TEnum, typename TSetter>
    ParameterApplicatorBuilder& addEnumValue(const std::string_view parameterId,
                                             const std::span<const std::pair<std::string_view, TEnum>>& mapping,
                                             const TEnum defaultValue, TSetter setter)
    {
        applicators_.emplace(parameterId,
                             [mapping, defaultValue, setter = std::move(setter)](
                                 const EffectParameterValue& value, EffectRenderingContext&, TSettings& settings)
                             {
                                 TEnum enumValue = defaultValue;
                                 if (const std::string* concreteValue = std::get_if<std::string>(&value))
                                 {

                                     for (const auto& [name, mappedValue] : mapping)
                                     {
                                         if (name == *concreteValue)
                                         {
                                             enumValue = mappedValue;
                                             break;
                                         }
                                     }
                                 }
                                 if (const uint8_t* concreteValue = std::get_if<uint8_t>(&value))
                                 {
                                     enumValue = static_cast<TEnum>(*concreteValue);
                                 }
                                 setter(settings, enumValue);
                             });
        return *this;
    }

    ParameterApplicatorBuilder& addWaveformSettingsApplicators()
    {
        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.minimumLevel = parsed; })
        {
            addWaveformFractionValue(MinimumLevelParameterId,
                                     [](TSettings& settings, const uint16_t value) { settings.minimumLevel = value; });
        }
        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.maximumLevel = parsed; })
        {
            addWaveformFractionValue(MaximumLevelParameterId,
                                     [](TSettings& settings, const uint16_t value) { settings.maximumLevel = value; });
        }
        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.phaseSkew = parsed; })
        {
            addWaveformFractionValue(PhaseSkewParameterId,
                                     [](TSettings& settings, const uint16_t value) { settings.phaseSkew = value; });
        }
        if constexpr (requires(TSettings candidate, const Waveform parsed) { candidate.waveform = parsed; })
        {
            addEnumValue(WaveformParameterId, std::span<const std::pair<std::string_view, Waveform>>(WaveformMapping),
                         Waveform::Sine, [](TSettings& settings, const Waveform value) { settings.waveform = value; });
        }

        return *this;
    }
    ParameterApplicatorBuilder& addSamplingOptions()
    {

        if constexpr (requires(const TSettings candidate) { candidate.samplingOptions; })
        {
            options = settings.samplingOptions;
            addEnumValue(WrapModeParameterId,
                         std::span<const std::pair<std::string_view, lw::colors::palettes::WrapMode>>(WrapModeMapping),
                         lw::colors::palettes::WrapMode::Circular,
                         [this](TSettings& settings, const lw::colors::palettes::WrapMode value)
                         { settings.samplingOptions.wrapMode = value; });
            addEnumValue(
                BlendModeParameterId,
                std::span<const std::pair<std::string_view, lw::colors::palettes::BlendMode>>(BlendModeMapping),
                lw::colors::palettes::BlendMode::Linear,
                [this](TSettings& settings, const lw::colors::palettes::BlendMode value)
                { settings.samplingOptions.blendMode = value; });
        }
    }

    [[nodiscard]] ParameterApplicatorMap<TSettings> build() && { return std::move(applicators_); }

    [[nodiscard]] ParameterApplicatorMap<TSettings> build() const& { return applicators_; }
};

template <typename TSettings> class DynamicSettingsApplicator
{
  private:
    ParameterApplicatorMap<TSettings> applicators_;

  protected:
    explicit DynamicSettingsApplicator(ParameterApplicatorMap<TSettings> applicators)
        : applicators_(std::move(applicators))
    {
    }

  public:
    TSettings apply(const EffectParameterSet& parameters, EffectRenderingContext& context,
                    TSettings settings = {}) const
    {
        for (const auto& [parameterId, value] : parameters)
        {
            const auto applicatorIt = applicators_.find(parameterId);
            if (applicatorIt != applicators_.end())
            {
                applicatorIt->second(value, context, settings);
            }
        }

        return settings;
    }
};

} // namespace PicoLED::Render::EffectsHelper