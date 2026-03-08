#include <unity.h>

#include "control/CommandBus.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "module/Module.h"
#include "module/ModuleManager.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"

using PicoLED::CommandBus;
using PicoLED::CommandContext;
using PicoLED::CommandResult;
using PicoLED::ConfigurationManager;
using PicoLED::ControlSource;
using PicoLED::HardwareManager;
using PicoLED::ICommandHandler;
using PicoLED::Kernel;
using PicoLED::Logger;
using PicoLED::Module;
using PicoLED::ModuleManager;
using PicoLED::Test::HostFsFixture;

namespace
{

struct SetBrightnessCommand
{
    uint8_t value = 0;
};

struct TogglePowerCommand
{
    bool enabled = false;
};

uint32_t testNow()
{
    return 200;
}

class BrightnessHandler : public ICommandHandler<SetBrightnessCommand>
{
public:
    CommandResult execute(const SetBrightnessCommand& command, const CommandContext& context) override
    {
        lastValue = command.value;
        lastCorrelationId = context.correlationId;
        return CommandResult::success(context.correlationId, 10, 11, "Brightness updated");
    }

    uint8_t lastValue = 0;
    uint32_t lastCorrelationId = 0;
};

class DuplicateBrightnessHandler : public ICommandHandler<SetBrightnessCommand>
{
public:
    CommandResult execute(const SetBrightnessCommand&, const CommandContext& context) override
    {
        return CommandResult::success(context.correlationId);
    }
};

class ModuleCommandHandler : public ICommandHandler<TogglePowerCommand>
{
public:
    CommandResult execute(const TogglePowerCommand& command, const CommandContext& context) override
    {
        lastEnabled = command.enabled;
        executions += 1;
        return CommandResult::success(context.correlationId, std::nullopt, 21, "Power updated");
    }

    bool lastEnabled = false;
    int executions = 0;
};

class CommandModule : public Module
{
public:
    explicit CommandModule(std::string_view name)
        : Module(name)
    {
    }

    bool registerCommandHandlers(PicoLED::CommandBus& commands) override
    {
        registrationCalls += 1;
        return commands.registerHandler<TogglePowerCommand>(name(), handler_);
    }

    int registrationCalls = 0;
    ModuleCommandHandler handler_;
};

class DuplicateRegistrationModule : public Module
{
public:
    explicit DuplicateRegistrationModule(std::string_view name, bool critical)
        : Module(name, 100, critical)
    {
    }

    bool registerCommandHandlers(PicoLED::CommandBus& commands) override
    {
        registrationCalls += 1;
        return commands.registerHandler<TogglePowerCommand>(name(), handler_);
    }

    int registrationCalls = 0;
    ModuleCommandHandler handler_;
};

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_command_bus_registers_and_executes_typed_handler()
{
    CommandBus bus;
    BrightnessHandler handler;
    DuplicateBrightnessHandler duplicateHandler;
    const CommandContext context{
        .source = ControlSource::Serial,
        .correlationId = 42,
        .timestampMs = 1234,
        .actor = "serial:test",
    };

    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessCommand>("brightness", handler));
    TEST_ASSERT_FALSE(bus.registerHandler<SetBrightnessCommand>("brightness-duplicate", duplicateHandler));
    TEST_ASSERT_TRUE(bus.hasHandler<SetBrightnessCommand>());
    TEST_ASSERT_EQUAL_UINT32(1, bus.handlerCount());

    const CommandResult result = bus.execute(SetBrightnessCommand{.value = 128}, context);

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", result.code.data());
    TEST_ASSERT_EQUAL_STRING("Brightness updated", result.message.data());
    TEST_ASSERT_EQUAL_UINT32(42, result.correlationId);
    TEST_ASSERT_TRUE(result.previousStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(10, result.previousStateVersion.value());
    TEST_ASSERT_TRUE(result.newStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(11, result.newStateVersion.value());
    TEST_ASSERT_EQUAL_UINT8(128, handler.lastValue);
    TEST_ASSERT_EQUAL_UINT32(42, handler.lastCorrelationId);
}

void test_command_bus_returns_stable_code_for_unknown_command()
{
    CommandBus bus;
    const CommandContext context{
        .source = ControlSource::Http,
        .correlationId = 77,
        .timestampMs = 2000,
        .actor = "http:test",
    };

    const CommandResult result = bus.execute(SetBrightnessCommand{.value = 64}, context);

    TEST_ASSERT_FALSE(result.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_NOT_SUPPORTED", result.code.data());
    TEST_ASSERT_EQUAL_STRING("No handler registered for command", result.message.data());
    TEST_ASSERT_EQUAL_UINT32(77, result.correlationId);
}

void test_kernel_registers_module_command_handlers_during_setup()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    CommandModule commandModule("command.module");
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, moduleManager, logger);
    const CommandContext context{
        .source = ControlSource::Module,
        .correlationId = 99,
        .timestampMs = 4000,
        .actor = "module:test",
    };

    TEST_ASSERT_TRUE(moduleManager.registerModule(commandModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(kernel.commands().hasHandler<TogglePowerCommand>());
    TEST_ASSERT_EQUAL_INT(1, commandModule.registrationCalls);

    const CommandResult result = kernel.commands().execute(TogglePowerCommand{.enabled = true}, context);

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_UINT32(99, result.correlationId);
    TEST_ASSERT_TRUE(result.newStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(21, result.newStateVersion.value());
    TEST_ASSERT_EQUAL_INT(1, commandModule.handler_.executions);
    TEST_ASSERT_TRUE(commandModule.handler_.lastEnabled);
}

void test_optional_module_registration_failure_degrades_and_unregisters_handlers()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    CommandModule firstModule("first.module");
    DuplicateRegistrationModule secondModule("second.module", false);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(firstModule));
    TEST_ASSERT_TRUE(moduleManager.registerModule(secondModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(kernel.begin());

    TEST_ASSERT_TRUE(kernel.isDegraded());
    TEST_ASSERT_FALSE(kernel.isFaulted());
    TEST_ASSERT_TRUE(firstModule.isEnabled());
    TEST_ASSERT_FALSE(secondModule.isEnabled());
    TEST_ASSERT_TRUE(kernel.commands().hasHandler<TogglePowerCommand>());
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());
    TEST_ASSERT_EQUAL_STRING("MODULE_COMMAND_REGISTRATION_FAILED", kernel.startupIssues().front().code.data());
    TEST_ASSERT_FALSE(kernel.startupIssues().front().isCritical);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_command_bus_registers_and_executes_typed_handler);
    RUN_TEST(test_command_bus_returns_stable_code_for_unknown_command);
    RUN_TEST(test_kernel_registers_module_command_handlers_during_setup);
    RUN_TEST(test_optional_module_registration_failure_degrades_and_unregisters_handlers);
    return UNITY_END();
}