#pragma once

#include <functional>
#include <memory>
#include <string_view>
#include <typeindex>
#include <utility>
#include <vector>

namespace lumalink
{



struct LazyServiceRegistry
{

    struct ServiceEntry
    {
        std::string_view tag{};
        std::shared_ptr<void> value{};
        std::type_index valueType{typeid(void)};
        std::function<std::shared_ptr<void>(LazyServiceRegistry&)> factory{};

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
    void set(const std::string_view tag, const std::function<std::shared_ptr<T>(LazyServiceRegistry&)>& factory)
    {
        setFactory<T>(
            tag,
            [factory](LazyServiceRegistry& services) -> std::shared_ptr<void>
            {
                return std::static_pointer_cast<void>(factory(services));
            });
    }

    template <typename T>
    void set(const std::string_view tag, const std::function<T*(LazyServiceRegistry&)>& factory)
    {
        setFactory<T>(
            tag,
            [factory](LazyServiceRegistry& services) -> std::shared_ptr<void>
            {
                return std::shared_ptr<void>(factory(services), [](void*) {});
            });
    }

    template <typename T>
    void set(const std::string_view tag, const std::function<T&(LazyServiceRegistry&)>& factory)
    {
        setFactory<T>(
            tag,
            [factory](LazyServiceRegistry& services) -> std::shared_ptr<void>
            {
                return std::shared_ptr<void>(&factory(services), [](void*) {});
            });
    }

    template <typename T> T* find(const std::string_view tag)
    {
        for (ServiceEntry& entry : services)
        {
            if (entry.tag != tag)
            {
                continue;
            }

            // Lazily create the service value the first time it is requested.
            materialize(entry);

            if (entry.valueType != std::type_index(typeid(T)))
            {
                return nullptr;
            }

            return static_cast<T*>(entry.value.get());
        }

        return nullptr;
    }

    template <typename T> T* find(const std::string_view tag) const
    {
        for (const ServiceEntry& entry : services)
        {
            if (entry.tag != tag)
            {
                continue;
            }

            if (entry.valueType != std::type_index(typeid(T)))
            {
                return nullptr;
            }

            return static_cast<T*>(entry.value.get());
        }

        return nullptr;
    }

    std::vector<ServiceEntry> services{};

  private:
        template <typename T>
        void setFactory(const std::string_view tag, std::function<std::shared_ptr<void>(LazyServiceRegistry&)> factory)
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

    void setShared(const std::string_view tag,
                   std::shared_ptr<void> value,
                   const std::type_index valueType,
                   std::function<std::shared_ptr<void>(LazyServiceRegistry&)> factory = {})
    {
        for (ServiceEntry& entry : services)
        {
            if (entry.tag == tag)
            {
                entry.value = std::move(value);
                entry.valueType = valueType;
                entry.factory = std::move(factory);
                return;
            }
        }

        services.push_back(ServiceEntry{tag, std::move(value), valueType, std::move(factory)});
    }
};

} // namespace lumalink