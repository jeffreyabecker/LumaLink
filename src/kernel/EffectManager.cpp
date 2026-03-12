#include "kernel/EffectManager.h"

namespace PicoLED
{

bool EffectManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!configurationManager_.ready())
    {
        return false;
    }

    initialized_ = true;
    return true;
}

bool EffectManager::ready() const
{
    return initialized_;
}

bool EffectManager::registerEffect(Render::EffectRegistration registration)
{
    if (!initialized_ || !registration.isValid() || find(registration.id) != nullptr)
    {
        return false;
    }

    registrations_.push_back(std::move(registration));
    catalogVersion_ += 1;
    return true;
}

bool EffectManager::registerEffectFromModule(std::string_view sourceModule, Render::EffectRegistration registration)
{
    if (!initialized_ || sourceModule.empty())
    {
        return false;
    }

    if (!registration.sourceModule.empty() && registration.sourceModule != sourceModule)
    {
        return false;
    }

    registration.sourceModule = std::string(sourceModule);
    return registerEffect(std::move(registration));
}

bool EffectManager::unregisterEffect(std::string_view effectId)
{
    if (!initialized_)
    {
        return false;
    }

    const auto originalSize = registrations_.size();
    registrations_.erase(std::remove_if(registrations_.begin(), registrations_.end(),
                                        [effectId](const Render::EffectRegistration& registration)
                                        { return registration.id == effectId; }),
                         registrations_.end());

    if (registrations_.size() == originalSize)
    {
        return false;
    }

    catalogVersion_ += 1;
    return true;
}

std::size_t EffectManager::unregisterEffectsFromModule(std::string_view sourceModule)
{
    if (!initialized_ || sourceModule.empty())
    {
        return 0;
    }

    const auto originalSize = registrations_.size();
    registrations_.erase(std::remove_if(registrations_.begin(), registrations_.end(),
                                        [sourceModule](const Render::EffectRegistration& registration)
                                        { return registration.sourceModule == sourceModule; }),
                         registrations_.end());

    const std::size_t removedCount = originalSize - registrations_.size();
    if (removedCount == 0)
    {
        return 0;
    }

    catalogVersion_ += 1;
    return removedCount;
}

const Render::EffectRegistration* EffectManager::find(std::string_view effectId) const
{
    if (!initialized_)
    {
        return nullptr;
    }

    for (const Render::EffectRegistration& registration : registrations_)
    {
        if (registration.id == effectId)
        {
            return &registration;
        }
    }

    return nullptr;
}

std::span<const Render::EffectRegistration> EffectManager::registrations() const
{
    if (!initialized_)
    {
        return {};
    }

    return std::span<const Render::EffectRegistration>(registrations_.data(), registrations_.size());
}

std::size_t EffectManager::registrationCount() const
{
    if (!initialized_)
    {
        return 0;
    }

    return registrations_.size();
}

uint32_t EffectManager::catalogVersion() const
{
    return catalogVersion_;
}

} // namespace PicoLED