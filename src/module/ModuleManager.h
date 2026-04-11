#pragma once

#include <ranges>
#include <string_view>
#include <vector>

#include "module/ModuleRegistration.h"
#include "module/ServiceRegistry.h"

namespace lumalink
{

class ModuleManager
{
  public:
    struct ModuleRegistrationView
    {
         Module* operator()(const ModuleRegistration& registration) const { return registration.get(); }
    };

    using ModuleRange = std::ranges::transform_view<std::ranges::ref_view<const std::vector<ModuleRegistration>>,
                                                    ModuleRegistrationView>;

     bool add(ModuleRegistration registration);

     ModuleRange modules() const;
     Module* findModule(std::string_view name) const;

     bool initialize(ServiceRegistry& services);
     bool configure(ServiceRegistry& services);
     bool start(ServiceRegistry& services);
    void shutdown(ServiceRegistry& services);

  private:
    void ensureModulesSorted();

    std::vector<ModuleRegistration> registrations_{};
    bool modulesSorted_ = true;
};

} // namespace lumalink