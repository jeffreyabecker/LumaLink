#include "kernel/EffectManager.h"

namespace LumaLink
{

bool EffectManager::registerEffect(Render::EffectRegistration registration)
{
    if (!registration.isValid() || find(registration.id) != nullptr)
    {
        return false;
    }

    registrations_.push_back(std::move(registration));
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

} // namespace LumaLink