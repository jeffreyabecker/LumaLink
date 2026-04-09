#pragma once

#include <cstdint>
#include <string_view>

#include "module/ServiceRegistry.h"

namespace lumalink
{

class Module
{
  public:
    explicit Module(std::string_view name, bool critical = false) : name_(name), critical_(critical) {}

    virtual ~Module() = default;

    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    [[nodiscard]] std::string_view name() const { return name_; }

    [[nodiscard]] bool isCritical() const { return critical_; }

    virtual bool initialize(ServiceRegistry& services)
    {
        (void)services;
        return true;
    }

    virtual bool configure(ServiceRegistry& services)
    {
        (void)services;
        return true;
    }

    virtual bool start(ServiceRegistry& services)
    {
        (void)services;
        return true;
    }

    virtual void shutdown(ServiceRegistry& services) { (void)services; }

  private:
    std::string_view name_;
    bool critical_ = false;
};

} // namespace lumalink