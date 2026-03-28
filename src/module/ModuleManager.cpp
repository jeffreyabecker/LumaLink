#include "module/ModuleManager.h"

#include <algorithm>

namespace PicoLED
{

namespace
{

template <std::ranges::input_range RegistrationRange, typename Callback>
bool forEachRegistration(RegistrationRange&& registrations, Callback&& callback)
{
    for (const auto& registration : registrations)
    {
        if (!callback(registration))
        {
            return false;
        }
    }

    return true;
}

template <typename Callback>
void forEachRegistrationReverse(std::vector<ModuleRegistration>& registrations, Callback&& callback)
{
    for (auto it = registrations.rbegin(); it != registrations.rend(); ++it)
    {
        callback(*it);
    }
}

} // namespace

bool ModuleManager::add(ModuleRegistration registration)
{
    if (registration.get() == nullptr || findModule(registration.get()->name()) != nullptr)
    {
        return false;
    }

    registrations_.push_back(std::move(registration));
    modulesSorted_ = false;
    return true;
}

ModuleManager::ModuleRange ModuleManager::modules() const
{
    return registrations_ | std::views::transform(ModuleRegistrationView{});
}

Module* ModuleManager::findModule(std::string_view name) const
{
    for (const ModuleRegistration& registration : registrations_)
    {
        if (registration.get() != nullptr && registration.get()->name() == name)
        {
            return registration.get();
        }
    }

    return nullptr;
}

bool ModuleManager::initialize(ServiceRegistry& services)
{
    ensureModulesSorted();
    return forEachRegistration(registrations_, [&services](const ModuleRegistration& registration)
                               { return registration.initialize(services); });
}

bool ModuleManager::configure(ServiceRegistry& services)
{
    ensureModulesSorted();
    return forEachRegistration(registrations_, [&services](const ModuleRegistration& registration)
                               { return registration.configure(services); });
}

bool ModuleManager::start(ServiceRegistry& services)
{
    ensureModulesSorted();
    return forEachRegistration(registrations_, [&services](const ModuleRegistration& registration)
                               { return registration.start(services); });
}

void ModuleManager::shutdown(ServiceRegistry& services)
{
    ensureModulesSorted();
    forEachRegistrationReverse(registrations_, [&services](const ModuleRegistration& registration)
                               { registration.shutdown(services); });
}

void ModuleManager::run()
{
    ensureModulesSorted();
    for (const ModuleRegistration& registration : registrations_)
    {
        registration.run();
    }
}

void ModuleManager::ensureModulesSorted()
{
    if (modulesSorted_)
    {
        return;
    }

    std::sort(registrations_.begin(), registrations_.end(),
              [](const ModuleRegistration& left, const ModuleRegistration& right)
              {
                  if (left.rank() == right.rank())
                  {
                      return left.get()->name() < right.get()->name();
                  }

                  return left.rank() < right.rank();
              });

    modulesSorted_ = true;
}

} // namespace PicoLED