#pragma once

#include <array>
#include <algorithm>
#include <cassert>
#include <concepts>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <typeindex>
#include <utility>
#include <vector>
#include "IRuntime.h"

namespace lumalink
{

namespace service_tags
{
static constexpr std::string_view ConfigurationManager = "configuration-manager";
static constexpr std::string_view ICreateRenderingResources = "create-rendering-resources";
static constexpr std::string_view HardwareManager = "hardware-manager";
static constexpr std::string_view RenderingManager = "rendering-manager";
static constexpr std::string_view RenderPipeline = "render-pipeline";
static constexpr std::string_view SystemControl = "system-control";
static constexpr std::string_view Tasks = "tasks";
static constexpr std::string_view Logger = "logger";
static constexpr std::string_view LoggerFactory = "logger-factory";
static constexpr std::string_view FileSystem = "filesystem";
static constexpr std::string_view NetworkTransportFactory = "network-transport-factory";
static constexpr std::string_view Runtime = "runtime";
static constexpr std::string_view ConfigPath = "config-path";
static constexpr std::string_view RenderCommandQueue = "app.render-command-queue";
} // namespace service_tags

struct ServiceRegistry
{

    struct ServiceEntry
    {
        std::string_view tag{};
        std::shared_ptr<void> value{};
        std::type_index valueType{typeid(void)};
        std::function<std::shared_ptr<void>(ServiceRegistry&)> factory{};
    };

    template <typename T> void set(const std::string_view tag, T* service)
    {
        setShared(tag, std::shared_ptr<void>(service, [](void*) {}), typeid(T));
    }

    template <typename T> void set(const std::string_view tag, T& service) { set(tag, &service); }

    template <typename T> void set(const std::string_view tag, std::shared_ptr<T> service)
    {
        setShared(tag, std::static_pointer_cast<void>(std::move(service)), typeid(T));
    }

    template <typename T>
    void set(const std::string_view tag, const std::function<std::shared_ptr<T>(ServiceRegistry&)>& factory)
    {
        setFactory<T>(tag, [factory](ServiceRegistry& services) -> std::shared_ptr<void>
                      { return std::static_pointer_cast<void>(factory(services)); });
    }

    template <typename TService, typename... TArgs>
    void registerService(const std::string_view tag, std::initializer_list<std::string_view> argServiceTags)
    {
        if (argServiceTags.size() != sizeof...(TArgs))
        {
            std::string reason = "registerService dependency tag count mismatch for service with tag ";
            reason.append(tag.data(), tag.size());

            auto* runtime = find<IRuntime>(service_tags::Runtime);
            if (runtime != nullptr)
            {
                runtime->abort(reason);
            }

            assert(false && "registerService dependency tag count mismatch");
            std::terminate();
        }

        std::array<std::string_view, sizeof...(TArgs)> dependencyTags{};
        std::copy(argServiceTags.begin(), argServiceTags.end(), dependencyTags.begin());

        set<TService>(tag,
                      [dependencyTags](ServiceRegistry& registry)
                      {
                          return constructShared<TService, TArgs...>(registry, dependencyTags,
                                                                     std::index_sequence_for<TArgs...>{});
                      });
    }

    template <typename T> void set(const std::string_view tag, const std::function<T*(ServiceRegistry&)>& factory)
    {
        setFactory<T>(tag, [factory](ServiceRegistry& services) -> std::shared_ptr<void>
                      { return std::shared_ptr<void>(factory(services), [](void*) {}); });
    }

    template <typename T> void set(const std::string_view tag, const std::function<T&(ServiceRegistry&)>& factory)
    {
        setFactory<T>(tag, [factory](ServiceRegistry& services) -> std::shared_ptr<void>
                      { return std::shared_ptr<void>(&factory(services), [](void*) {}); });
    }

    template <typename T> T* find(const std::string_view tag)
    {
        auto inner = findShared<T>(tag);
        return inner ? inner.get() : nullptr;
    }

    template <typename T> std::shared_ptr<T> findShared(const std::string_view tag)
    {
        auto serviceIterator = std::find_if(services.begin(), services.end(),
                                            [tag](const ServiceEntry& entry) { return entry.tag == tag; });

        if (serviceIterator == services.end())
        {
            return {};
        }

        materialize(*serviceIterator);

        if (serviceIterator->valueType != std::type_index(typeid(T)))
        {
            return {};
        }

        return std::shared_ptr<T>(serviceIterator->value, static_cast<T*>(serviceIterator->value.get()));
    }

    template <typename T> T& findRequired(const std::string_view tag)
    {
        auto* service = find<T>(tag);
        if (!service)
        {
            auto runtime = find<IRuntime>(service_tags::Runtime);
            if (runtime)
            {
                std::string reason = "Service with tag ";
                reason.append(tag.data(), tag.size());
                reason += " not found.";
                runtime->abort(reason);
            }
            else
            {
                assert(false && "Service not found and runtime not available to abort with reason");
                std::terminate();
            }
        }
        return *service;
    }

    template <typename T> bool has(const std::string_view tag) const
    {
        auto serviceIterator = std::find_if(services.begin(), services.end(),
                                            [tag](const ServiceEntry& entry) { return entry.tag == tag; });

        if (serviceIterator == services.end())
        {
            return false;
        }
        return serviceIterator->valueType == std::type_index(typeid(T));
    }

    std::vector<ServiceEntry> services{};

  private:
    template <typename TService, typename... TArgs, std::size_t... TIndices>
    static std::shared_ptr<TService>
    constructShared(ServiceRegistry& registry, const std::array<std::string_view, sizeof...(TArgs)>& dependencyTags,
                    std::index_sequence<TIndices...>)
    {
        return std::make_shared<TService>(registry.findRequired<TArgs>(dependencyTags[TIndices])...);
    }

    template <typename T>
    void setFactory(const std::string_view tag, std::function<std::shared_ptr<void>(ServiceRegistry&)> factory)
    {
        setShared(tag, std::shared_ptr<void>{}, typeid(T), std::move(factory));
    }

    void materialize(ServiceEntry& entry)
    {
        if (entry.value || !entry.factory)
        {
            return;
        }

        entry.value = entry.factory(*this);
    }

    void setShared(const std::string_view tag, std::shared_ptr<void> value, const std::type_index valueType,
                   std::function<std::shared_ptr<void>(ServiceRegistry&)> factory = {})
    {
        auto serviceIterator = std::find_if(services.begin(), services.end(),
                                            [tag](const ServiceEntry& entry) { return entry.tag == tag; });

        if (serviceIterator != services.end())
        {
            serviceIterator->value = std::move(value);
            serviceIterator->valueType = valueType;
            serviceIterator->factory = std::move(factory);
            return;
        }

        services.push_back(ServiceEntry{tag, std::move(value), valueType, std::move(factory)});
    }
};

template <typename TService, typename TImplementation = TService>
    requires std::derived_from<TImplementation, TService> && std::default_initializable<TImplementation>
std::function<std::shared_ptr<TService>(ServiceRegistry&)> defaultFactory()
{
    return [](ServiceRegistry&) -> std::shared_ptr<TService> { return std::make_shared<TImplementation>(); };
}

} // namespace lumalink