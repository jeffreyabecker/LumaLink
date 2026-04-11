#include "modules/effects_core/firmware/EffectManager.h"

namespace lumalink
{

bool EffectManager::registerEffect(render::EffectRegistration registration)
{
    if (!registration.isValid() || find(registration.id) != nullptr)
    {
        return false;
    }

    registrations_.push_back(std::move(registration));
    return true;
}

const render::EffectRegistration* EffectManager::find(std::string_view effectId) const
{
    for (const render::EffectRegistration& registration : registrations_)
    {
        if (registration.id == effectId)
        {
            return &registration;
        }
    }

    return nullptr;
}

std::span<const render::EffectRegistration> EffectManager::registrations() const
{
    return std::span<const render::EffectRegistration>(registrations_.data(), registrations_.size());
}

} // namespace lumalink