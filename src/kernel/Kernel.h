#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"

namespace PicoLED
{

enum class KernelPhase : uint8_t
{
    Constructed,
    Configuring,
    SettingUp,
    Starting,
    Running,
    Degraded,
    Faulted,
};

struct StartupIssue
{
    std::string_view subsystem;
    std::string_view code;
    std::string_view message;
    bool isCritical;
};

class Kernel
{
public:
    Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager);

    bool configure();
    bool setup();
    bool begin();
    void loop();

    [[nodiscard]] KernelPhase phase() const;
    [[nodiscard]] std::span<const StartupIssue> startupIssues() const;
    [[nodiscard]] bool isDegraded() const;
    [[nodiscard]] bool isFaulted() const;

private:
    static constexpr std::size_t MaxStartupIssues = 8;

    [[nodiscard]] bool handleInvalidTransition(KernelPhase expectedPhase, std::string_view attemptedAction);
    [[nodiscard]] bool transitionTo(KernelPhase nextPhase);
    void addIssue(std::string_view subsystem, std::string_view code, std::string_view message, bool isCritical);

    ConfigurationManager& configurationManager_;
    HardwareManager& hardwareManager_;
    KernelPhase phase_ = KernelPhase::Constructed;
    std::array<StartupIssue, MaxStartupIssues> startupIssues_{};
    std::size_t startupIssueCount_ = 0;
};

} // namespace PicoLED