#pragma once

#include <concepts>
#include <functional>
#include <memory>
#include <tuple>

#include "module/Module.h"
#include "module/ServiceRegistry.h"

namespace PicoLED
{

class ModuleManager;

struct ModuleRegistration
{
  public:
    template <typename TModule> using InitializeFunction = std::function<bool(TModule*, ServiceRegistry&)>;
    template <typename TModule> using ConfigureFunction = std::function<bool(TModule*, ServiceRegistry&)>;
    template <typename TModule> using RunFunction = std::function<void(TModule*)>;

    [[nodiscard]] Module* get() const { return module_.get(); }
    [[nodiscard]] uint16_t rank() const { return module_->rank(); }

    template <typename TModule>
        requires std::derived_from<TModule, Module> && std::default_initializable<TModule>
    static ModuleRegistration create(InitializeFunction<TModule> onInitialize = nullptr,
                                     ConfigureFunction<TModule> onConfigure = nullptr,
                                     RunFunction<TModule> onRun = nullptr)
    {
        auto module = std::make_unique<TModule>();

        ModuleRegistration registration;
        registration.module_ = std::move(module);
        registration.onInitialize_ =
            [onInitialize = std::move(onInitialize)](Module* moduleInstance, ServiceRegistry& services)
        {
            if (moduleInstance == nullptr)
            {
                return false;
            }

            TModule& typedModule = static_cast<TModule&>(*moduleInstance);
            const bool dispatched = dispatchInitialize(typedModule, services);
            const bool extended = onInitialize == nullptr ? true : onInitialize(&typedModule, services);
            return dispatched && extended;
        };
        registration.onConfigure_ =
            [onConfigure = std::move(onConfigure)](Module* moduleInstance, ServiceRegistry& services)
        {
            if (moduleInstance == nullptr)
            {
                return false;
            }

            TModule& typedModule = static_cast<TModule&>(*moduleInstance);
            const bool dispatched = dispatchConfigure(typedModule, services);
            const bool extended = onConfigure == nullptr ? true : onConfigure(&typedModule, services);
            return dispatched && extended;
        };
        registration.onRun_ = [onRun = std::move(onRun)](Module* moduleInstance)
        {
            if (moduleInstance == nullptr)
            {
                return;
            }

            TModule& typedModule = static_cast<TModule&>(*moduleInstance);
            dispatchRun(typedModule);
            if (onRun != nullptr)
            {
                onRun(&typedModule);
            }
        };

        return registration;
    }

  private:
    using InitializeCallback = std::function<bool(Module*, ServiceRegistry&)>;
    using ConfigureCallback = std::function<bool(Module*, ServiceRegistry&)>;
    using RunCallback = std::function<void(Module*)>;

    friend class ModuleManager;

    std::unique_ptr<Module> module_{};
    InitializeCallback onInitialize_{};
    ConfigureCallback onConfigure_{};
    RunCallback onRun_{};

    [[nodiscard]] bool initialize(ServiceRegistry& services) const
    {
        return onInitialize_ == nullptr ? true : onInitialize_(module_.get(), services);
    }

    [[nodiscard]] bool configure(ServiceRegistry& services) const
    {
        return onConfigure_ == nullptr ? true : onConfigure_(module_.get(), services);
    }

    void run() const
    {
        if (onRun_ != nullptr)
        {
            onRun_(module_.get());
        }
    }

    template <typename TModule> [[nodiscard]] static bool dispatchInitialize(TModule& module, ServiceRegistry& services)
    {
        return module.initialize(services);
    }

    template <typename TModule> [[nodiscard]] static bool dispatchConfigure(TModule& module, ServiceRegistry& services)
    {
        if constexpr (requires(TModule& candidate, ServiceRegistry& allServices) {
                          { candidate.configure(allServices) } -> std::convertible_to<bool>;
                      })
        {
            return module.configure(services);
        }

        bool succeeded = true;
        const auto serviceTuple = moduleServicesAsTuple(services);
        std::apply([&module, &succeeded](auto... servicePointers)
                   { ((succeeded = succeeded && tryConfigureWithService(module, servicePointers)), ...); },
                   serviceTuple);

        return succeeded;
    }

    template <typename TModule> static void dispatchRun(TModule& module) { module.run(); }

    template <typename TModule, typename TService>
    [[nodiscard]] static bool tryConfigureWithService(TModule& module, TService* service)
    {
        if (service == nullptr)
        {
            return true;
        }

        if constexpr (requires(TModule& candidate, TService& dependency) {
                          { candidate.configure(dependency) } -> std::convertible_to<bool>;
                      })
        {
            return module.configure(*service);
        }

        return true;
    }
};

} // namespace PicoLED