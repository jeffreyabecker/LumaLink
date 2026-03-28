#pragma once

#include <any>
#include <memory>
#include <string_view>
#include <tuple>
#include <vector>

#include "platform/IHttpServer.h"
#include "platform/ITransportFactory.h"

namespace PicoLED
{

namespace MsgBus
{
class MessageBus;
}

class EffectManager;
class Logger;
class PaletteCatalogStore;
class PresetValueStore;
class RenderPipeline;
class RenderingManager;
class Tasks;
class OutputFactory;

using MessageBus = MsgBus::MessageBus;

struct ServiceRegistry
{
    static constexpr std::string_view EffectManagerServiceTag = "effect-manager";
    static constexpr std::string_view PaletteCatalogStoreServiceTag = "palette-catalog-store";
    static constexpr std::string_view PresetValueStoreServiceTag = "preset-value-store";
    static constexpr std::string_view RenderingManagerServiceTag = "rendering-manager";
    static constexpr std::string_view OutputFactoryServiceTag = "output-factory";
    static constexpr std::string_view RenderPipelineServiceTag = "render-pipeline";
    static constexpr std::string_view TasksServiceTag = "tasks";
    static constexpr std::string_view LoggerServiceTag = "logger";
    static constexpr std::string_view MessageBusServiceTag = "message-bus";
    static constexpr std::string_view HttpTransportFactoryServiceTag = "http-transport-factory";
    static constexpr std::string_view HttpServerServiceTag = "http-server";
    static constexpr std::string_view HttpServerConfigServiceTag = "http-server-config";

    struct ServiceEntry
    {
        std::string_view tag{};
        std::any value{};
    };

    template <typename T> void set(const std::string_view tag, T* service) { setAny(tag, std::make_any<T*>(service)); }

    template <typename T> void set(const std::string_view tag, T& service) { set(tag, &service); }

    template <typename T> [[nodiscard]] T* find(const std::string_view tag) const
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

[[nodiscard]] inline auto moduleServicesAsTuple(ServiceRegistry& services)
{
    return std::tuple<EffectManager*, PaletteCatalogStore*, PresetValueStore*, RenderingManager*, Tasks*, Logger*,
                      MessageBus*>{services.find<EffectManager>(ServiceRegistry::EffectManagerServiceTag),
                                   services.find<PaletteCatalogStore>(ServiceRegistry::PaletteCatalogStoreServiceTag),
                                   services.find<PresetValueStore>(ServiceRegistry::PresetValueStoreServiceTag),
                                   services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag),
                                   services.find<Tasks>(ServiceRegistry::TasksServiceTag),
                                   services.find<Logger>(ServiceRegistry::LoggerServiceTag),
                                   services.find<MessageBus>(ServiceRegistry::MessageBusServiceTag)};
}

} // namespace PicoLED