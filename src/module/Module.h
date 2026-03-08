#pragma once

#include <cstdint>
#include <string_view>

namespace PicoLED
{

class CommandBus;
class Kernel;
class QueryBus;

class Module
{
public:
    explicit Module(std::string_view name,
                    uint16_t rank = 100,
                    bool critical = false,
                    bool enabledByDefault = true)
        : name_(name),
          rank_(rank),
          critical_(critical),
          enabled_(enabledByDefault)
    {
    }

    virtual ~Module() = default;

    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    [[nodiscard]] std::string_view name() const
    {
        return name_;
    }

    [[nodiscard]] uint16_t rank() const
    {
        return rank_;
    }

    [[nodiscard]] bool isCritical() const
    {
        return critical_;
    }

    [[nodiscard]] bool isEnabled() const
    {
        return enabled_;
    }

    void setEnabled(bool enabled)
    {
        enabled_ = enabled;
    }

    virtual bool configure(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual bool setup(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual bool registerCommandHandlers(CommandBus& commands)
    {
        (void)commands;
        return true;
    }

    virtual bool registerQueryHandlers(QueryBus& queries)
    {
        (void)queries;
        return true;
    }

    virtual bool begin(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual void loop(Kernel& kernel)
    {
        (void)kernel;
    }

private:
    std::string_view name_;
    uint16_t rank_ = 100;
    bool critical_ = false;
    bool enabled_ = true;
};

} // namespace PicoLED