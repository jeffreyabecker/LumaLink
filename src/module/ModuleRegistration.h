#pragma once

#include <concepts>
#include <functional>
#include <memory>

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
    template <typename TModule> using StartFunction = std::function<bool(TModule*, ServiceRegistry&)>;
    template <typename TModule> using ShutdownFunction = std::function<void(TModule*, ServiceRegistry&)>;
    template <typename TModule> using RunFunction = std::function<void(TModule*)>;

    [[nodiscard]] Module* get() const { return module_.get(); }
    [[nodiscard]] uint16_t rank() const { return module_->rank(); }

    template <typename TModule>
        requires std::derived_from<TModule, Module> && std::default_initializable<TModule>
    static ModuleRegistration
    create(InitializeFunction<TModule> onInitialize = nullptr, ConfigureFunction<TModule> onConfigure = nullptr,
           StartFunction<TModule> onStart = nullptr, ShutdownFunction<TModule> onShutdown = nullptr,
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
        registration.onStart_ = [onStart = std::move(onStart)](Module* moduleInstance, ServiceRegistry& services)
        {
            if (moduleInstance == nullptr)
            {
                return false;
            }

            TModule& typedModule = static_cast<TModule&>(*moduleInstance);
            const bool dispatched = dispatchStart(typedModule, services);
            const bool extended = onStart == nullptr ? true : onStart(&typedModule, services);
            return dispatched && extended;
        };
        registration.onShutdown_ =
            [onShutdown = std::move(onShutdown)](Module* moduleInstance, ServiceRegistry& services)
        {
            if (moduleInstance == nullptr)
            {
                return;
            }

            TModule& typedModule = static_cast<TModule&>(*moduleInstance);
            dispatchShutdown(typedModule, services);
            if (onShutdown != nullptr)
            {
                onShutdown(&typedModule, services);
            }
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
    using StartCallback = std::function<bool(Module*, ServiceRegistry&)>;
    using ShutdownCallback = std::function<void(Module*, ServiceRegistry&)>;
    using RunCallback = std::function<void(Module*)>;

    friend class ModuleManager;

    std::unique_ptr<Module> module_{};
    InitializeCallback onInitialize_{};
    ConfigureCallback onConfigure_{};
    StartCallback onStart_{};
    ShutdownCallback onShutdown_{};
    RunCallback onRun_{};

    [[nodiscard]] bool initialize(ServiceRegistry& services) const
    {
        return onInitialize_ == nullptr ? true : onInitialize_(module_.get(), services);
    }

    [[nodiscard]] bool configure(ServiceRegistry& services) const
    {
        return onConfigure_ == nullptr ? true : onConfigure_(module_.get(), services);
    }

    [[nodiscard]] bool start(ServiceRegistry& services) const
    {
        return onStart_ == nullptr ? true : onStart_(module_.get(), services);
    }

    void shutdown(ServiceRegistry& services) const
    {
        if (onShutdown_ != nullptr)
        {
            onShutdown_(module_.get(), services);
        }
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
        return module.configure(services);
    }

    template <typename TModule> [[nodiscard]] static bool dispatchStart(TModule& module, ServiceRegistry& services)
    {
        return module.start(services);
    }

    template <typename TModule> static void dispatchShutdown(TModule& module, ServiceRegistry& services)
    {
        module.shutdown(services);
    }

    template <typename TModule> static void dispatchRun(TModule& module) { module.run(); }
};

} // namespace PicoLED