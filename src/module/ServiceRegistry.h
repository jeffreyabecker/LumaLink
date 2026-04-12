#pragma once

#include <any>
#include <string_view>
#include <vector>

namespace lumalink
{

class ConfigurationManager;
class HardwareManager;
class ICreatePalettes;
class IFindEffectRegistrations;
class Logger;
class EffectManager;
class PaletteCatalogStore;
class PresetValueStore;
class RenderPipeline;
class RenderingManager;
class SceneApplicationService;
class SceneManager;
class SystemControlService;
class Tasks;
class OutputFactory;
class IRuntimeControlSurface;
class IRuntimeServices;

struct ServiceRegistry
{
    static constexpr std::string_view ConfigurationManagerServiceTag = "configuration-manager";
    static constexpr std::string_view EffectManagerServiceTag = "effect-manager";
    static constexpr std::string_view PaletteCatalogStoreServiceTag = "palette-catalog-store";
    static constexpr std::string_view IFindEffectRegistrationsServiceTag = "effect-registrations";
    static constexpr std::string_view ICreatePalettesServiceTag = "create-palettes";
    static constexpr std::string_view SceneManagerServiceTag = "scene-manager";
    static constexpr std::string_view SceneApplicationServiceTag = "scene-application";
    static constexpr std::string_view PresetValueStoreServiceTag = "preset-value-store";
    static constexpr std::string_view HardwareManagerServiceTag = "hardware-manager";
    static constexpr std::string_view RenderingManagerServiceTag = "rendering-manager";
    static constexpr std::string_view OutputFactoryServiceTag = "output-factory";
    static constexpr std::string_view RenderPipelineServiceTag = "render-pipeline";
    static constexpr std::string_view SystemControlServiceTag = "system-control";
    static constexpr std::string_view TasksServiceTag = "tasks";
    static constexpr std::string_view LoggerServiceTag = "logger";
    static constexpr std::string_view FileSystemServiceTag = "filesystem";
    static constexpr std::string_view NetworkTransportFactoryServiceTag = "network-transport-factory";
    static constexpr std::string_view HttpServerServiceTag = "http-server";
    static constexpr std::string_view HttpServerConfigServiceTag = "http-server-config";
    static constexpr std::string_view HttpListenPortServiceTag = "http-listen-port";
    static constexpr std::string_view HttpOpenApiAccessorServiceTag = "http-openapi-accessor";
    static constexpr std::string_view RuntimeControlServiceTag = "runtime-control";
    static constexpr std::string_view RuntimeServicesServiceTag = "runtime-services";

    struct ServiceEntry
    {
        std::string_view tag{};
        std::any value{};
    };

    template <typename T> void set(const std::string_view tag, T* service) { setAny(tag, std::make_any<T*>(service)); }

    template <typename T> void set(const std::string_view tag, T& service) { set(tag, &service); }

    template <typename T>  T* find(const std::string_view tag) const
    {
        for (const ServiceEntry& entry : services)
        {
            if (entry.tag != tag)
            {
                continue;
            }

            if (const auto* service = std::any_cast<T*>(&entry.value))
            {
                return *service;
            }

            return nullptr;
        }

        return nullptr;
    }

    std::vector<ServiceEntry> services{};

  private:
    void setAny(const std::string_view tag, std::any value)
    {
        for (ServiceEntry& entry : services)
        {
            if (entry.tag == tag)
            {
                entry.value = std::move(value);
                return;
            }
        }

        services.push_back(ServiceEntry{tag, std::move(value)});
    }
};

} // namespace lumalink