#pragma once

#include <cstdint>
#include <string_view>

#include "module/ServiceRegistry.h"

namespace PicoLED
{

class Module
{
  public:
    static constexpr uint16_t StartupRequiredRank = 0;

    explicit Module(std::string_view name, uint16_t rank = 100, bool critical = false)
        : name_(name), rank_(rank), critical_(critical)
    {
    }

    virtual ~Module() = default;

    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    [[nodiscard]] std::string_view name() const { return name_; }

    [[nodiscard]] uint16_t rank() const { return rank_; }

    [[nodiscard]] bool isCritical() const { return critical_ || rank_ == StartupRequiredRank; }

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

    virtual void run() {}

  private:
    std::string_view name_;
    uint16_t rank_ = 100;
    bool critical_ = false;
};

} // namespace PicoLED