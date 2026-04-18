#pragma once

#include <algorithm>
#include <functional>
#include <memory>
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
static constexpr std::string_view CatalogManager = "catalog-manager";
static constexpr std::string_view ICreateRenderingResources = "create-rendering-resources";

static constexpr std::string_view SceneManager = "scene-manager";
static constexpr std::string_view SceneApplication = "scene-application";
static constexpr std::string_view PresetValueStore = "preset-value-store";
static constexpr std::string_view HardwareManager = "hardware-manager";
static constexpr std::string_view RenderingManager = "rendering-manager";
static constexpr std::string_view RenderPipeline = "render-pipeline";
static constexpr std::string_view SystemControl = "system-control";
static constexpr std::string_view Tasks = "tasks";
static constexpr std::string_view Logger = "logger";
static constexpr std::string_view FileSystem = "filesystem";
static constexpr std::string_view NetworkTransportFactory = "network-transport-factory";
static constexpr std::string_view HttpServer = "http-server";
static constexpr std::string_view HttpServerConfig = "http-server-config";
static constexpr std::string_view HttpListenPort = "http-listen-port";
static constexpr std::string_view HttpOpenApiAccessor = "http-openapi-accessor";
static constexpr std::string_view Runtime = "runtime";
static constexpr std::string_view ConfigPath = "config-path";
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
        auto serviceIterator = std::find_if(services.begin(), services.end(),
                                            [tag](const ServiceEntry& entry) { return entry.tag == tag; });

        if (serviceIterator == services.end())
        {
            return nullptr;
        }

        materialize(*serviceIterator);

        if (serviceIterator->valueType != std::type_index(typeid(T)))
        {
            return nullptr;
        }

        return static_cast<T*>(serviceIterator->value.get());
    }
    template <typename T> T& findRequired(const std::string_view tag)
    {
        auto* service = find<T>(tag);
        if(!service)
        {
            auto runtime = find<IRuntime>(service_tags::Runtime);
            if(runtime){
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

} // namespace lumalink