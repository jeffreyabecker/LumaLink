#include <fstream>
#include <cstring>
#include <vector>

#include <unity.h>

#include "control/CommandBus.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteCatalogStore.h"
#include "module/Module.h"
#include "module/ModuleManager.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"
#include "TestPaletteFactories.h"

using PicoLED::CommandBus;
using PicoLED::CommandContext;
using PicoLED::CommandExecutionResult;
using PicoLED::CommandResult;
using PicoLED::CommandValidationResult;
using PicoLED::CommandValidationResults;
using PicoLED::CommandValidationStage;
using PicoLED::ConfigurationManager;
using PicoLED::ControlSource;
using PicoLED::HardwareManager;
using PicoLED::ICommandHandler;
using PicoLED::Kernel;
using PicoLED::Logger;
using PicoLED::Module;
using PicoLED::ModuleManager;
using PicoLED::PaletteCatalogStore;
using PicoLED::Test::HostFsFixture;

namespace
{

void writeDefaultPalettes(HostFsFixture& fixture)
{
    std::filesystem::create_directories(fixture.rootPath() / "config");
    const std::string palettePath = (fixture.rootPath() / "config" / "default-palettes.json").string();
    std::ofstream file(palettePath, std::ios::binary | std::ios::trunc);
    file << std::string(R"({
    "version": 1,
    "palettes": [
        {
            "id": "sunset",
            "displayName": "Sunset",
            "sortOrder": 10.0,
            "source": {
                "stops": ")") +
                PicoLED::Test::makeFullRangeStopPaletteSource("000000", "FFFFFF") +
                R"("
            }
        }
    ]
})";
}

struct SetBrightnessCommand
{
    static constexpr std::string_view TypeKey = "command.set-brightness";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["value"],"properties":{"value":{"type":"integer","minimum":0,"maximum":255}}})json";

    uint8_t value = 0;

    [[nodiscard]] static SetBrightnessCommand fromJsonObject(const JsonObject& json)
    {
        SetBrightnessCommand command;
        command.value = json["value"] | 0;
        return command;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["value"] = value;
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct TogglePowerCommand
{
    static constexpr std::string_view TypeKey = "command.toggle-power";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["enabled"],"properties":{"enabled":{"type":"boolean"}}})json";

    bool enabled = false;

    [[nodiscard]] static TogglePowerCommand fromJsonObject(const JsonObject& json)
    {
        TogglePowerCommand command;
        command.enabled = json["enabled"] | false;
        return command;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["enabled"] = enabled;
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

uint32_t testNow()
{
    return 200;
}

class BrightnessHandler : public ICommandHandler<SetBrightnessCommand>
{
  public:
    CommandExecutionResult execute(const SetBrightnessCommand& command, const CommandContext& context) override
    {
        lastValue = command.value;
        lastCorrelationId = context.correlationId;
        lastTimestampMs = context.timestampMs;
        lastSource = context.source;
        lastActor = context.actor;
        return CommandResult::success(context.correlationId, 10, 11, "Brightness updated");
    }

    uint8_t lastValue = 0;
    uint32_t lastCorrelationId = 0;
    uint32_t lastTimestampMs = 0;
    ControlSource lastSource = ControlSource::Module;
    std::string lastActor;
};

class DuplicateBrightnessHandler : public ICommandHandler<SetBrightnessCommand>
{
  public:
    CommandExecutionResult execute(const SetBrightnessCommand&, const CommandContext& context) override
    {
        return CommandResult::success(context.correlationId);
    }
};

class BrightnessSchemaValidator
{
  public:
    CommandValidationResult validate(const SetBrightnessCommand& command, const CommandContext&)
    {
        validationCalls += 1;
        if (command.value > 200)
        {
            return CommandValidationResult::failure("CMD_SCHEMA_INVALID", "Brightness payload exceeds supported range");
        }

        return CommandValidationResult::success();
    }

    int validationCalls = 0;
};

class BrightnessSemanticValidator
{
  public:
    CommandValidationResult validate(const SetBrightnessCommand& command, const CommandContext&)
    {
        validationCalls += 1;
        if (command.value > 100)
        {
            return CommandValidationResult::failure("CMD_SEMANTIC_INVALID", "Brightness must be between 0 and 100");
        }

        return CommandValidationResult::success();
    }

    int validationCalls = 0;
};

class SourceAwarePolicyValidator
{
  public:
    CommandValidationResult validate(const SetBrightnessCommand&, const CommandContext& context)
    {
        validationCalls += 1;
        lastSource = context.source;

        if (context.source == ControlSource::Ddp)
        {
            return CommandValidationResult::failure("CMD_POLICY_DENIED",
                                                    "DDP source may not issue brightness commands");
        }

        return CommandValidationResult::success();
    }

    int validationCalls = 0;
    ControlSource lastSource = ControlSource::Module;
};

class FailingSemanticValidator
{
  public:
    FailingSemanticValidator(std::string code, std::string message)
        : code_(std::move(code)), message_(std::move(message))
    {
    }

    CommandValidationResult validate(const SetBrightnessCommand&, const CommandContext&)
    {
        validationCalls += 1;
        return CommandValidationResult::failure(code_, message_);
    }

    int validationCalls = 0;

  private:
    std::string code_;
    std::string message_;
};

class StagedBrightnessHandler : public ICommandHandler<SetBrightnessCommand>
{
  public:
    using ValidationFn = std::function<CommandValidationResult(const SetBrightnessCommand&, const CommandContext&)>;

    struct StageEntry
    {
        CommandValidationStage stage = CommandValidationStage::Semantic;
        ValidationFn validate;
    };

    explicit StagedBrightnessHandler(BrightnessHandler& handler) : handler_(handler) {}

    void addValidation(CommandValidationStage stage, ValidationFn validate)
    {
        stages_.push_back(StageEntry{
            .stage = stage,
            .validate = std::move(validate),
        });
    }

    CommandExecutionResult execute(const SetBrightnessCommand& command, const CommandContext& context) override
    {
        for (CommandValidationStage stage :
             {CommandValidationStage::Schema, CommandValidationStage::Semantic, CommandValidationStage::Policy})
        {
            CommandValidationResults failures;

            for (const StageEntry& entry : stages_)
            {
                if (entry.stage != stage)
                {
                    continue;
                }

                CommandValidationResult result = entry.validate(command, context);
                if (!result.ok)
                {
                    failures.push_back(std::move(result));
                }
            }

            if (!failures.empty())
            {
                return std::unexpected(std::move(failures));
            }
        }

        return handler_.execute(command, context);
    }

  private:
    BrightnessHandler& handler_;
    std::vector<StageEntry> stages_;
};

class ModuleCommandHandler : public ICommandHandler<TogglePowerCommand>
{
  public:
    CommandExecutionResult execute(const TogglePowerCommand& command, const CommandContext& context) override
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
    explicit CommandModule(std::string_view name) : Module(name) {}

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
    explicit DuplicateRegistrationModule(std::string_view name, bool critical) : Module(name, 100, critical) {}

    bool registerCommandHandlers(PicoLED::CommandBus& commands) override
    {
        registrationCalls += 1;
        return commands.registerHandler<TogglePowerCommand>(name(), handler_);
    }

    int registrationCalls = 0;
    ModuleCommandHandler handler_;
};

class OrderedBrightnessHandler : public ICommandHandler<SetBrightnessCommand>
{
  public:
    CommandExecutionResult execute(const SetBrightnessCommand& command, const CommandContext& context) override
    {
        const uint32_t previousVersion = stateVersion;
        appliedValues.push_back(command.value);
        stateVersion += 1;
        correlationHistory.push_back(context.correlationId);

        return CommandResult::success(context.correlationId, previousVersion, stateVersion, "Brightness ordered");
    }

    std::vector<uint8_t> appliedValues;
    std::vector<uint32_t> correlationHistory;
    uint32_t stateVersion = 0;
};

} // namespace

static_assert(PicoLED::IsCommandContract<SetBrightnessCommand>);
static_assert(PicoLED::IsCommandContract<TogglePowerCommand>);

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

    SetBrightnessCommand command;
    command.value = 128;

    const CommandResult result = bus.execute(command, context);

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

    SetBrightnessCommand command;
    command.value = 64;

    const CommandResult result = bus.execute(command, context);

    TEST_ASSERT_FALSE(result.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_NOT_SUPPORTED", result.code.data());
    TEST_ASSERT_EQUAL_STRING("No handler registered for command", result.message.data());
    TEST_ASSERT_EQUAL_UINT32(77, result.correlationId);
}

void test_command_bus_execute_overload_builds_default_context_from_source_and_actor()
{
    CommandBus bus;
    BrightnessHandler handler;
    SetBrightnessCommand command;
    command.value = 25;

    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessCommand>("brightness", handler));

    setMillis(4321);

    const CommandResult result = bus.execute(command, ControlSource::Serial, "serial:shortcut");

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", result.code.c_str());
    TEST_ASSERT_NOT_EQUAL(0, result.correlationId);
    TEST_ASSERT_EQUAL_UINT8(25, handler.lastValue);
    TEST_ASSERT_EQUAL_UINT32(result.correlationId, handler.lastCorrelationId);
    TEST_ASSERT_EQUAL_UINT32(4321, handler.lastTimestampMs);
    TEST_ASSERT_EQUAL(ControlSource::Serial, handler.lastSource);
    TEST_ASSERT_EQUAL_STRING("serial:shortcut", handler.lastActor.c_str());
}

void test_command_bus_runs_validation_before_handler_execution()
{
    CommandBus bus;
    BrightnessHandler executionHandler;
    StagedBrightnessHandler handler(executionHandler);
    BrightnessSchemaValidator schemaValidator;
    BrightnessSemanticValidator semanticValidator;
    const CommandContext context{
        .source = ControlSource::Serial,
        .correlationId = 78,
        .timestampMs = 2001,
        .actor = "serial:test",
    };

    handler.addValidation(CommandValidationStage::Schema,
                          [&schemaValidator](const SetBrightnessCommand& command, const CommandContext& stageContext)
                          { return schemaValidator.validate(command, stageContext); });
    handler.addValidation(CommandValidationStage::Semantic,
                          [&semanticValidator](const SetBrightnessCommand& command, const CommandContext& stageContext)
                          { return semanticValidator.validate(command, stageContext); });
    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessCommand>("brightness", handler));

    SetBrightnessCommand command;
    command.value = 150;

    const CommandResult result = bus.execute(command, context);

    TEST_ASSERT_FALSE(result.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_SEMANTIC_INVALID", result.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Brightness must be between 0 and 100", result.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(78, result.correlationId);
    TEST_ASSERT_EQUAL_INT(1, schemaValidator.validationCalls);
    TEST_ASSERT_EQUAL_INT(1, semanticValidator.validationCalls);
    TEST_ASSERT_EQUAL_INT(0, executionHandler.lastValue);
    TEST_ASSERT_EQUAL_UINT32(0, executionHandler.lastCorrelationId);
}

void test_command_validation_behavior_is_source_consistent_for_shared_validator()
{
    CommandBus bus;
    BrightnessHandler executionHandler;
    StagedBrightnessHandler handler(executionHandler);
    BrightnessSemanticValidator semanticValidator;

    handler.addValidation(CommandValidationStage::Semantic,
                          [&semanticValidator](const SetBrightnessCommand& command, const CommandContext& stageContext)
                          { return semanticValidator.validate(command, stageContext); });
    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessCommand>("brightness", handler));

    const CommandContext httpContext{
        .source = ControlSource::Http,
        .correlationId = 90,
        .timestampMs = 1000,
        .actor = "http:test",
    };
    const CommandContext serialContext{
        .source = ControlSource::Serial,
        .correlationId = 91,
        .timestampMs = 1001,
        .actor = "serial:test",
    };
    const CommandContext ddpContext{
        .source = ControlSource::Ddp,
        .correlationId = 92,
        .timestampMs = 1002,
        .actor = "ddp:test",
    };

    SetBrightnessCommand command;
    command.value = 150;

    const CommandResult httpResult = bus.execute(command, httpContext);
    const CommandResult serialResult = bus.execute(command, serialContext);
    const CommandResult ddpResult = bus.execute(command, ddpContext);

    TEST_ASSERT_FALSE(httpResult.ok);
    TEST_ASSERT_FALSE(serialResult.ok);
    TEST_ASSERT_FALSE(ddpResult.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_SEMANTIC_INVALID", httpResult.code.c_str());
    TEST_ASSERT_EQUAL_STRING("CMD_SEMANTIC_INVALID", serialResult.code.c_str());
    TEST_ASSERT_EQUAL_STRING("CMD_SEMANTIC_INVALID", ddpResult.code.c_str());
    TEST_ASSERT_EQUAL_STRING(httpResult.message.c_str(), serialResult.message.c_str());
    TEST_ASSERT_EQUAL_STRING(httpResult.message.c_str(), ddpResult.message.c_str());
    TEST_ASSERT_EQUAL_INT(3, semanticValidator.validationCalls);
    TEST_ASSERT_EQUAL_UINT8(0, executionHandler.lastValue);
}

void test_command_validation_policy_stage_can_use_source_context()
{
    CommandBus bus;
    BrightnessHandler executionHandler;
    StagedBrightnessHandler handler(executionHandler);
    SourceAwarePolicyValidator policyValidator;
    const CommandContext context{
        .source = ControlSource::Ddp,
        .correlationId = 93,
        .timestampMs = 1003,
        .actor = "ddp:test",
    };

    handler.addValidation(CommandValidationStage::Policy,
                          [&policyValidator](const SetBrightnessCommand& command, const CommandContext& stageContext)
                          { return policyValidator.validate(command, stageContext); });
    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessCommand>("brightness", handler));

    SetBrightnessCommand command;
    command.value = 75;

    const CommandResult result = bus.execute(command, context);

    TEST_ASSERT_FALSE(result.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_POLICY_DENIED", result.code.c_str());
    TEST_ASSERT_EQUAL_STRING("DDP source may not issue brightness commands", result.message.c_str());
    TEST_ASSERT_EQUAL_INT(1, policyValidator.validationCalls);
    TEST_ASSERT_EQUAL(ControlSource::Ddp, policyValidator.lastSource);
    TEST_ASSERT_EQUAL_UINT32(0, executionHandler.lastCorrelationId);
}

void test_command_bus_collapses_multiple_validation_failures_to_primary_error()
{
    CommandBus bus;
    BrightnessHandler executionHandler;
    StagedBrightnessHandler handler(executionHandler);
    FailingSemanticValidator firstValidator("CMD_SEMANTIC_INVALID", "Brightness must be between 0 and 100");
    FailingSemanticValidator secondValidator("CMD_BRIGHTNESS_RULE", "Brightness conflicts with current policy");
    const CommandContext context{
        .source = ControlSource::Http,
        .correlationId = 94,
        .timestampMs = 1004,
        .actor = "http:test",
    };

    handler.addValidation(CommandValidationStage::Semantic,
                          [&firstValidator](const SetBrightnessCommand& command, const CommandContext& stageContext)
                          { return firstValidator.validate(command, stageContext); });
    handler.addValidation(CommandValidationStage::Semantic,
                          [&secondValidator](const SetBrightnessCommand& command, const CommandContext& stageContext)
                          { return secondValidator.validate(command, stageContext); });
    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessCommand>("brightness", handler));

    SetBrightnessCommand command;
    command.value = 150;

    const CommandResult result = bus.execute(command, context);

    TEST_ASSERT_FALSE(result.ok);
    TEST_ASSERT_EQUAL_UINT32(94, result.correlationId);
    TEST_ASSERT_EQUAL_STRING("CMD_SEMANTIC_INVALID", result.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Brightness must be between 0 and 100", result.message.c_str());
    TEST_ASSERT_EQUAL_INT(1, firstValidator.validationCalls);
    TEST_ASSERT_EQUAL_INT(1, secondValidator.validationCalls);
    TEST_ASSERT_EQUAL_UINT32(0, executionHandler.lastCorrelationId);
}

void test_command_bus_execute_detailed_returns_full_validation_vector()
{
    CommandBus bus;
    BrightnessHandler executionHandler;
    StagedBrightnessHandler handler(executionHandler);
    FailingSemanticValidator firstValidator("CMD_SEMANTIC_INVALID", "Brightness must be between 0 and 100");
    FailingSemanticValidator secondValidator("CMD_BRIGHTNESS_RULE", "Brightness conflicts with current policy");
    const CommandContext context{
        .source = ControlSource::Http,
        .correlationId = 95,
        .timestampMs = 1005,
        .actor = "http:test",
    };

    handler.addValidation(CommandValidationStage::Semantic,
                          [&firstValidator](const SetBrightnessCommand& command, const CommandContext& stageContext)
                          { return firstValidator.validate(command, stageContext); });
    handler.addValidation(CommandValidationStage::Semantic,
                          [&secondValidator](const SetBrightnessCommand& command, const CommandContext& stageContext)
                          { return secondValidator.validate(command, stageContext); });
    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessCommand>("brightness", handler));

    SetBrightnessCommand command;
    command.value = 150;

    const CommandExecutionResult result = bus.executeDetailed(command, context);

    TEST_ASSERT_FALSE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(2, result.error().size());
    TEST_ASSERT_FALSE(result.error()[0].ok);
    TEST_ASSERT_FALSE(result.error()[1].ok);
    TEST_ASSERT_EQUAL_STRING("CMD_SEMANTIC_INVALID", result.error()[0].code.c_str());
    TEST_ASSERT_EQUAL_STRING("Brightness must be between 0 and 100", result.error()[0].message.c_str());
    TEST_ASSERT_EQUAL_STRING("CMD_BRIGHTNESS_RULE", result.error()[1].code.c_str());
    TEST_ASSERT_EQUAL_STRING("Brightness conflicts with current policy", result.error()[1].message.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, executionHandler.lastCorrelationId);
}

void test_kernel_registers_module_command_handlers_during_setup()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    CommandModule commandModule("command.module");
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);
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

    TogglePowerCommand command;
    command.enabled = true;

    const CommandResult result = kernel.commands().execute(command, context);

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_UINT32(99, result.correlationId);
    TEST_ASSERT_TRUE(result.newStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(21, result.newStateVersion.value());
    TEST_ASSERT_EQUAL_INT(1, commandModule.handler_.executions);
    TEST_ASSERT_TRUE(commandModule.handler_.lastEnabled);
}

void test_kernel_command_execution_logs_correlation_id_to_diagnostics()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    CommandModule commandModule("command.module");
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);
    std::array<PicoLED::LogEvent, 8> snapshot{};
    const CommandContext context{
        .source = ControlSource::Serial,
        .correlationId = 1234,
        .timestampMs = 5000,
        .actor = "serial:test",
    };

    TEST_ASSERT_TRUE(moduleManager.registerModule(commandModule));
    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    TogglePowerCommand command;
    command.enabled = true;

    const CommandResult result = kernel.commands().execute(command, context);
    const std::size_t copied = logger.snapshot(snapshot);

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_UINT32(1234, result.correlationId);
    TEST_ASSERT_EQUAL_UINT32(1, copied);
    TEST_ASSERT_EQUAL_UINT32(1234, snapshot[0].correlationId);
    TEST_ASSERT_EQUAL(PicoLED::LogLevel::Info, snapshot[0].level);
    TEST_ASSERT_TRUE(snapshot[0].scope.has_value());
    TEST_ASSERT_EQUAL_STRING("command:command.toggle-power", snapshot[0].scope->c_str());
    TEST_ASSERT_NOT_EQUAL(nullptr, std::strstr(snapshot[0].message.c_str(), "code=CMD_OK"));
    TEST_ASSERT_NOT_EQUAL(nullptr, std::strstr(snapshot[0].message.c_str(), "source=serial"));
}

void test_command_bus_preserves_deterministic_command_ordering()
{
    CommandBus bus;
    OrderedBrightnessHandler handler;

    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessCommand>("brightness", handler));

    SetBrightnessCommand firstCommand;
    firstCommand.value = 10;

    SetBrightnessCommand secondCommand;
    secondCommand.value = 20;

    SetBrightnessCommand thirdCommand;
    thirdCommand.value = 30;

    const CommandContext firstContext{
        .source = ControlSource::Serial,
        .correlationId = 201,
        .timestampMs = 1000,
        .actor = "serial:first",
    };
    const CommandContext secondContext{
        .source = ControlSource::Serial,
        .correlationId = 202,
        .timestampMs = 1001,
        .actor = "serial:second",
    };
    const CommandContext thirdContext{
        .source = ControlSource::Serial,
        .correlationId = 203,
        .timestampMs = 1002,
        .actor = "serial:third",
    };

    const CommandResult firstResult = bus.execute(firstCommand, firstContext);
    const CommandResult secondResult = bus.execute(secondCommand, secondContext);
    const CommandResult thirdResult = bus.execute(thirdCommand, thirdContext);

    TEST_ASSERT_TRUE(firstResult.ok);
    TEST_ASSERT_TRUE(secondResult.ok);
    TEST_ASSERT_TRUE(thirdResult.ok);
    TEST_ASSERT_EQUAL_UINT32(0, firstResult.previousStateVersion.value());
    TEST_ASSERT_EQUAL_UINT32(1, firstResult.newStateVersion.value());
    TEST_ASSERT_EQUAL_UINT32(1, secondResult.previousStateVersion.value());
    TEST_ASSERT_EQUAL_UINT32(2, secondResult.newStateVersion.value());
    TEST_ASSERT_EQUAL_UINT32(2, thirdResult.previousStateVersion.value());
    TEST_ASSERT_EQUAL_UINT32(3, thirdResult.newStateVersion.value());
    TEST_ASSERT_EQUAL_UINT32(3, handler.appliedValues.size());
    TEST_ASSERT_EQUAL_UINT8(10, handler.appliedValues[0]);
    TEST_ASSERT_EQUAL_UINT8(20, handler.appliedValues[1]);
    TEST_ASSERT_EQUAL_UINT8(30, handler.appliedValues[2]);
    TEST_ASSERT_EQUAL_UINT32(3, handler.correlationHistory.size());
    TEST_ASSERT_EQUAL_UINT32(201, handler.correlationHistory[0]);
    TEST_ASSERT_EQUAL_UINT32(202, handler.correlationHistory[1]);
    TEST_ASSERT_EQUAL_UINT32(203, handler.correlationHistory[2]);
}

void test_optional_module_registration_failure_degrades_and_unregisters_handlers()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    CommandModule firstModule("first.module");
    DuplicateRegistrationModule secondModule("second.module", false);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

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
    RUN_TEST(test_command_bus_execute_overload_builds_default_context_from_source_and_actor);
    RUN_TEST(test_command_bus_runs_validation_before_handler_execution);
    RUN_TEST(test_command_validation_behavior_is_source_consistent_for_shared_validator);
    RUN_TEST(test_command_validation_policy_stage_can_use_source_context);
    RUN_TEST(test_command_bus_collapses_multiple_validation_failures_to_primary_error);
    RUN_TEST(test_command_bus_execute_detailed_returns_full_validation_vector);
    RUN_TEST(test_kernel_registers_module_command_handlers_during_setup);
    RUN_TEST(test_kernel_command_execution_logs_correlation_id_to_diagnostics);
    RUN_TEST(test_command_bus_preserves_deterministic_command_ordering);
    RUN_TEST(test_optional_module_registration_failure_degrades_and_unregisters_handlers);
    return UNITY_END();
}