#include "module/ModuleManager.h"

#include "Logger.h"

namespace lumalink
{

namespace
{

void logModuleLifecycleFailure(ServiceRegistry& services, const ModuleRegistration& registration,
                               const std::string_view stage)
{
    auto* loggerFactory = services.find<ILoggerFactory>(service_tags::LoggerFactory);
    Module* module = registration.get();
    const std::string_view moduleName = module == nullptr ? std::string_view{"<null>"} : module->name();

    if (loggerFactory != nullptr)
    {
        Logger logger = loggerFactory->createLogger("core.module-manager");
        logger.log<LogLevel::Error>("Module {} failed during {}", moduleName, stage);
    }
}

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
    return forEachRegistration(registrations_,
                               [&services](const ModuleRegistration& registration)
                               {
                                   const bool succeeded = registration.initialize(services);
                                   if (!succeeded)
                                   {
                                       logModuleLifecycleFailure(services, registration, "initialize");
                                   }

                                   return succeeded;
                               });
}

bool ModuleManager::configure(ServiceRegistry& services)
{

    return forEachRegistration(registrations_,
                               [&services](const ModuleRegistration& registration)
                               {
                                   const bool succeeded = registration.configure(services);
                                   if (!succeeded)
                                   {
                                       logModuleLifecycleFailure(services, registration, "configure");

                                       if (auto* runtime = services.find<IRuntime>(service_tags::Runtime))
                                       {
                                           Module* module = registration.get();
                                           const std::string_view moduleName =
                                               module == nullptr ? std::string_view{"<null>"} : module->name();
                                           std::string reason = "Module configure failed: ";
                                           reason.append(moduleName.data(), moduleName.size());
                                           runtime->abort(reason);
                                       }
                                   }

                                   return succeeded;
                               });
}

bool ModuleManager::start(ServiceRegistry& services)
{

    return forEachRegistration(registrations_,
                               [&services](const ModuleRegistration& registration)
                               {
                                   const bool succeeded = registration.start(services);
                                   if (!succeeded)
                                   {
                                       logModuleLifecycleFailure(services, registration, "start");
                                   }

                                   return succeeded;
                               });
}

void ModuleManager::shutdown(ServiceRegistry& services)
{

    forEachRegistrationReverse(registrations_, [&services](const ModuleRegistration& registration)
                               { return registration.shutdown(services); });
}

} // namespace lumalink