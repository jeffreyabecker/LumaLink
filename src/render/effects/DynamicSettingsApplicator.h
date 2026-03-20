#pragma once

#include <functional>
#include <map>
#include <string_view>
#include <utility>

#include "render/effects/ApplySettings.h"

namespace PicoLED::Render::EffectsHelper
{

template <typename TSettings>
using ParameterApplicator = std::function<void(const EffectParameterValue&, EffectRenderingContext&, TSettings&)>;

template <typename TSettings> using ParameterApplicatorMap = std::map<std::string_view, ParameterApplicator<TSettings>>;

template <typename TSettings>
using SharedSettingsParser = bool (*)(std::string_view, const EffectParameterValue&, TSettings&);

template <typename TSettings>
inline void addSharedSettingsApplicator(ParameterApplicatorMap<TSettings>& applicators,
                                        const std::string_view parameterId,
                                        const SharedSettingsParser<TSettings> parser)
{
    applicators.emplace(parameterId,
                        [parameterId, parser](const EffectParameterValue& value, EffectRenderingContext&,
                                              TSettings& settings) { (void)parser(parameterId, value, settings); });
}

template <typename TSettings>
inline void addRateApplicator(ParameterApplicatorMap<TSettings>& applicators, const std::string_view parameterId)
{
    addSharedSettingsApplicator(applicators, parameterId, &applyRateParameters<TSettings>);
}

template <typename TSettings>
inline void addUnitIntervalApplicator(ParameterApplicatorMap<TSettings>& applicators,
                                      const std::string_view parameterId)
{
    addSharedSettingsApplicator(applicators, parameterId, &applyUnitIntervalParameters<TSettings>);
}

template <typename TSettings>
inline void addWaveformApplicator(ParameterApplicatorMap<TSettings>& applicators, const std::string_view parameterId)
{
    addSharedSettingsApplicator(applicators, parameterId, &applyWaveformParameters<TSettings>);
}

template <typename TSettings>
inline void addEnumApplicator(ParameterApplicatorMap<TSettings>& applicators, const std::string_view parameterId)
{
    addSharedSettingsApplicator(applicators, parameterId, &applyEnumParameters<TSettings>);
}

template <typename TSettings>
inline void addPaletteSamplingApplicator(ParameterApplicatorMap<TSettings>& applicators,
                                         const std::string_view parameterId)
{
    addSharedSettingsApplicator(applicators, parameterId, &applyPaletteSamplingParameters<TSettings>);
}

template <typename TSettings> inline void addWaveformSettingsApplicators(ParameterApplicatorMap<TSettings>& applicators)
{
    addUnitIntervalApplicator(applicators, PhaseOffsetFractionParameterId);
    addWaveformApplicator(applicators, PhaseSkewParameterId);
    addWaveformApplicator(applicators, MinimumLevelParameterId);
    addWaveformApplicator(applicators, MaximumLevelParameterId);
    addWaveformApplicator(applicators, WaveformParameterId);
}

template <typename TSettings>
inline void addBackgroundSettingsApplicators(ParameterApplicatorMap<TSettings>& applicators)
{
    addEnumApplicator(applicators, BackgroundModeParameterId);
    addUnitIntervalApplicator(applicators, BackgroundLevelParameterId);
}

template <typename TSettings>
inline void addPaletteSamplingSettingsApplicators(ParameterApplicatorMap<TSettings>& applicators)
{
    addPaletteSamplingApplicator(applicators, WrapModeParameterId);
    addPaletteSamplingApplicator(applicators, BlendModeParameterId);
    addPaletteSamplingApplicator(applicators, ScalePaletteParameterId);
    addPaletteSamplingApplicator(applicators, PaletteStepParameterId);
}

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