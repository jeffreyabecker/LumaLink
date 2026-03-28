#pragma once

#include <ranges>
#include <string_view>
#include <vector>

#include "module/ModuleRegistration.h"
#include "module/ServiceRegistry.h"

namespace PicoLED
{

class ModuleManager
{
  public:
    struct ModuleRegistrationView
    {
        [[nodiscard]] Module* operator()(const ModuleRegistration& registration) const { return registration.get(); }
    };

    using ModuleRange = std::ranges::transform_view<std::ranges::ref_view<const std::vector<ModuleRegistration>>,
                                                    ModuleRegistrationView>;

    [[nodiscard]] bool add(ModuleRegistration registration);

    [[nodiscard]] ModuleRange modules() const;
    [[nodiscard]] Module* findModule(std::string_view name) const;

    [[nodiscard]] bool initialize(ServiceRegistry& services);
    [[nodiscard]] bool configure(ServiceRegistry& services);
    [[nodiscard]] bool start(ServiceRegistry& services);
    void shutdown(ServiceRegistry& services);
    void run();

  private:
    void ensureModulesSorted();

    std::vector<ModuleRegistration> registrations_{};
    bool modulesSorted_ = true;
};

} // namespace PicoLED