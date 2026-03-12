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
    if (!registration.isValid() || find(registration.id) != nullptr)
    {
        return false;
    }

    registrations_.push_back(std::move(registration));
    catalogVersion_ += 1;
    return true;
}

bool EffectManager::unregisterEffect(std::string_view effectId)
{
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

const Render::EffectRegistration* EffectManager::find(std::string_view effectId) const
{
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
    return std::span<const Render::EffectRegistration>(registrations_.data(), registrations_.size());
}

std::size_t EffectManager::registrationCount() const
{
    return registrations_.size();
}

uint32_t EffectManager::catalogVersion() const
{
    return catalogVersion_;
}

Render::BaseEffectPtr EffectManager::createEffect(std::string_view effectId) const
{
    const Render::EffectRegistration* registration = find(effectId);
    if (registration == nullptr)
    {
        return {};
    }

    return registration->createInstance();
}

} // namespace PicoLED