#include "modules/http/firmware/HttpPresetService.h"

namespace PicoLED
{

HttpPresetService::HttpPresetService(PresetValueStore& presetValueStore) : presetValueStore_(presetValueStore)
{
}

std::vector<std::string> HttpPresetService::keys(std::string_view startsWith) const
{
    return presetValueStore_.keys(startsWith);
}

std::optional<std::string> HttpPresetService::getValue(std::string_view key) const
{
    return presetValueStore_.getValue(key);
}

std::optional<std::string> HttpPresetService::validateKey(std::string_view key) const
{
    return PresetValueStore::validateKey(key);
}

uint32_t HttpPresetService::stateVersion() const
{
    return presetValueStore_.stateVersion();
}

HttpPresetMutationResult HttpPresetService::setValue(std::string_view key, std::string_view value) const
{
    if (const std::optional<std::string> error = PresetValueStore::validateKey(key); error.has_value())
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::InvalidRequest, presetValueStore_.stateVersion(),
                                        std::string(key)};
    }

    if (value.size() > PresetValueStore::MaxValueBytes)
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::InvalidRequest, presetValueStore_.stateVersion(),
                                        std::string(key)};
    }

    if (!presetValueStore_.setValue(key, value))
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::Conflict, presetValueStore_.stateVersion(),
                                        std::string(key)};
    }

    return HttpPresetMutationResult{HttpPresetMutationOutcome::Ok, presetValueStore_.stateVersion(), std::string(key)};
}

HttpPresetMutationResult HttpPresetService::removeValue(std::string_view key) const
{
    if (const std::optional<std::string> error = PresetValueStore::validateKey(key); error.has_value())
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::InvalidRequest, presetValueStore_.stateVersion(),
                                        std::string(key)};
    }

    if (!presetValueStore_.getValue(key).has_value())
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::NotFound, presetValueStore_.stateVersion(),
                                        std::string(key)};
    }

    if (!presetValueStore_.removeValue(key))
    {
        return HttpPresetMutationResult{HttpPresetMutationOutcome::Conflict, presetValueStore_.stateVersion(),
                                        std::string(key)};
    }

    return HttpPresetMutationResult{HttpPresetMutationOutcome::Ok, presetValueStore_.stateVersion(), std::string(key)};
}

} // namespace PicoLED