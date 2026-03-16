#include <string>

#include "control/CommandBus.h"
#include <unity.h>

#include "control/ControlCatalogProvider.h"
#include "control/ControlDispatcher.h"
#include "control/contracts/catalog/ControlCatalogContracts.h"
#include "control/support/ControlSupport.h"

using PicoLED::CommandBus;
using PicoLED::CommandExecutionResult;
using PicoLED::CommandResult;
using PicoLED::CommandValidationResult;
using PicoLED::CommandValidationResults;
using PicoLED::ControlCatalogProvider;
using PicoLED::ControlCatalogQueryHandler;
using PicoLED::ControlCatalogReadModel;
using PicoLED::ControlContractKind;
using PicoLED::ControlDispatcher;
using PicoLED::ControlRequestEnvelope;
using PicoLED::ControlResponseEnvelope;
using PicoLED::GetControlCatalogQuery;
using PicoLED::ICommandHandler;
using PicoLED::IQueryHandler;
using PicoLED::makeCommandContractDescriptor;
using PicoLED::makeCommandResponseEnvelope;
using PicoLED::makeDetailedCommandResponseEnvelope;
using PicoLED::makeQueryContractDescriptor;
using PicoLED::makeQueryResponseEnvelope;
using PicoLED::QueryBus;
using PicoLED::QueryResult;

namespace
{

struct ApplyStateCommand
{
    static constexpr std::string_view TypeKey = "command.state.apply";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["enabled"],"properties":{"enabled":{"type":"boolean"}}})json";

    bool enabled = false;

    [[nodiscard]] static ApplyStateCommand fromJsonObject(const JsonObjectConst& json)
    {
        ApplyStateCommand command;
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

struct GetStateQuery
{
    static constexpr std::string_view TypeKey = "query.state.get";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetStateQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetStateQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct StateReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","enabled"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"enabled":{"type":"boolean"}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    bool enabled = false;

    [[nodiscard]] static StateReadModel fromJsonObject(const JsonObjectConst& json)
    {
        StateReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.enabled = json["enabled"] | false;
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        json["enabled"] = enabled;
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

class ApplyStateCommandHandler : public ICommandHandler<ApplyStateCommand>
{
  public:
    PicoLED::CommandExecutionResult execute(const ApplyStateCommand& command,
                                            const PicoLED::CommandContext& context) override
    {
        enabled_ = command.enabled;
        stateVersion_ += 1;
        return CommandResult::success(context.correlationId, stateVersion_ - 1, stateVersion_, "Applied state");
    }

    [[nodiscard]] bool enabled() const { return enabled_; }

  private:
    bool enabled_ = false;
    uint32_t stateVersion_ = 0;
};

class RejectStateCommandHandler : public ICommandHandler<ApplyStateCommand>
{
  public:
    CommandExecutionResult execute(const ApplyStateCommand&, const PicoLED::CommandContext&) override
    {
        return std::unexpected(CommandValidationResults{
            CommandValidationResult::failure("CMD_STATE_DISABLED", "State change is disabled"),
            CommandValidationResult::failure("CMD_STATE_POLICY", "State change violates policy window"),
        });
    }
};

class GetStateQueryHandler : public IQueryHandler<GetStateQuery, StateReadModel>
{
  public:
    explicit GetStateQueryHandler(const ApplyStateCommandHandler& commandHandler) : commandHandler_(commandHandler) {}

    QueryResult<StateReadModel> execute(const GetStateQuery&, const PicoLED::QueryContext& context) override
    {
        StateReadModel model;
        model.stateVersion = 17;
        model.enabled = commandHandler_.enabled();
        return QueryResult<StateReadModel>::success(model, context.correlationId, "State snapshot");
    }

  private:
    const ApplyStateCommandHandler& commandHandler_;
};

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_command_contract_descriptor_infers_schema_and_provider()
{
    const auto descriptor =
        makeCommandContractDescriptor<ApplyStateCommand>("serial.control", R"json({"type":"object"})json");

    TEST_ASSERT_EQUAL_STRING("command.state.apply", descriptor.id.c_str());
    TEST_ASSERT_EQUAL(static_cast<int>(ControlContractKind::Command), static_cast<int>(descriptor.kind));
    TEST_ASSERT_EQUAL_STRING("serial.control", descriptor.provider.c_str());
    TEST_ASSERT_EQUAL_STRING(ApplyStateCommand::JsonSchema.data(), descriptor.requestSchema.c_str());
    TEST_ASSERT_EQUAL_STRING(R"json({"type":"object"})json", descriptor.responseSchema.c_str());
    TEST_ASSERT_TRUE(descriptor.enabled);
    TEST_ASSERT_TRUE(descriptor.stateMutating);
}

void test_query_contract_descriptor_infers_request_and_response_schemas()
{
    const auto descriptor = makeQueryContractDescriptor<GetStateQuery, StateReadModel>("serial.control");

    TEST_ASSERT_EQUAL_STRING("query.state.get", descriptor.id.c_str());
    TEST_ASSERT_EQUAL(static_cast<int>(ControlContractKind::Query), static_cast<int>(descriptor.kind));
    TEST_ASSERT_EQUAL_STRING("serial.control", descriptor.provider.c_str());
    TEST_ASSERT_EQUAL_STRING(GetStateQuery::JsonSchema.data(), descriptor.requestSchema.c_str());
    TEST_ASSERT_EQUAL_STRING(StateReadModel::JsonSchema.data(), descriptor.responseSchema.c_str());
    TEST_ASSERT_FALSE(descriptor.stateMutating);
}

void test_command_response_envelope_uses_new_state_version_and_catalog_generation()
{
    const CommandResult result = CommandResult::success(41, 3, 4, "Applied");
    const ControlResponseEnvelope envelope = makeCommandResponseEnvelope(result, 9);

    TEST_ASSERT_TRUE(envelope.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", envelope.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Applied", envelope.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(41, envelope.correlationId);
    TEST_ASSERT_TRUE(envelope.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(4, *envelope.stateVersion);
    TEST_ASSERT_TRUE(envelope.catalogGeneration.has_value());
    TEST_ASSERT_EQUAL_UINT32(9, *envelope.catalogGeneration);
    TEST_ASSERT_TRUE(envelope.payloadJson.empty());
    TEST_ASSERT_TRUE(envelope.validationErrors.empty());
}

void test_command_response_envelope_preserves_full_validation_vector()
{
    const CommandExecutionResult result = std::unexpected(CommandValidationResults{
        CommandValidationResult::failure("CMD_STATE_DISABLED", "State change is disabled"),
        CommandValidationResult::failure("CMD_STATE_POLICY", "State change violates policy window"),
    });

    const ControlResponseEnvelope envelope = makeDetailedCommandResponseEnvelope(result, 42, 9);

    TEST_ASSERT_FALSE(envelope.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_STATE_DISABLED", envelope.code.c_str());
    TEST_ASSERT_EQUAL_STRING("State change is disabled", envelope.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(42, envelope.correlationId);
    TEST_ASSERT_TRUE(envelope.catalogGeneration.has_value());
    TEST_ASSERT_EQUAL_UINT32(9, *envelope.catalogGeneration);
    TEST_ASSERT_EQUAL_UINT32(2, envelope.validationErrors.size());
    TEST_ASSERT_EQUAL_STRING("CMD_STATE_DISABLED", envelope.validationErrors[0].code.c_str());
    TEST_ASSERT_EQUAL_STRING("CMD_STATE_POLICY", envelope.validationErrors[1].code.c_str());
}

void test_query_response_envelope_serializes_payload_and_state_version()
{
    StateReadModel model;
    model.stateVersion = 17;
    model.enabled = true;

    const QueryResult<StateReadModel> result = QueryResult<StateReadModel>::success(model, 73, "Snapshot");
    const ControlResponseEnvelope envelope = makeQueryResponseEnvelope(result, 12);

    TEST_ASSERT_TRUE(envelope.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", envelope.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Snapshot", envelope.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(73, envelope.correlationId);
    TEST_ASSERT_TRUE(envelope.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(17, *envelope.stateVersion);
    TEST_ASSERT_TRUE(envelope.catalogGeneration.has_value());
    TEST_ASSERT_EQUAL_UINT32(12, *envelope.catalogGeneration);
    TEST_ASSERT_FALSE(envelope.payloadJson.empty());
    TEST_ASSERT_NOT_NULL(strstr(envelope.payloadJson.c_str(), "\"stateVersion\":17"));
    TEST_ASSERT_NOT_NULL(strstr(envelope.payloadJson.c_str(), "\"enabled\":true"));
}

void test_control_catalog_provider_registers_contracts_and_builds_snapshot()
{
    ControlCatalogProvider provider;

    TEST_ASSERT_TRUE(provider.registerCommandContract<ApplyStateCommand>("serial.control"));
    TEST_ASSERT_TRUE((provider.registerQueryContract<GetStateQuery, StateReadModel>("kernel")));
    TEST_ASSERT_TRUE(provider.hasContract("command.state.apply"));
    TEST_ASSERT_TRUE(provider.hasContract("query.state.get"));

    const ControlCatalogReadModel snapshot = provider.snapshot();

    TEST_ASSERT_EQUAL_UINT32(1, snapshot.schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(2, snapshot.catalogGeneration);
    TEST_ASSERT_EQUAL_UINT32(2, snapshot.stateVersion);
    TEST_ASSERT_EQUAL_UINT32(2, snapshot.contracts.size());
    TEST_ASSERT_EQUAL_STRING("command.state.apply", snapshot.contracts[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("serial.control", snapshot.contracts[0].provider.c_str());
    TEST_ASSERT_EQUAL_STRING("query.state.get", snapshot.contracts[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("kernel", snapshot.contracts[1].provider.c_str());
}

void test_control_catalog_provider_unregisters_provider_and_bumps_generation()
{
    ControlCatalogProvider provider;

    TEST_ASSERT_TRUE(provider.registerCommandContract<ApplyStateCommand>("serial.control"));
    TEST_ASSERT_TRUE((provider.registerQueryContract<GetStateQuery, StateReadModel>("serial.control")));
    TEST_ASSERT_TRUE((provider.registerQueryContract<GetControlCatalogQuery, ControlCatalogReadModel>("kernel")));

    const uint32_t beforeUnregisterGeneration = provider.catalogGeneration();

    TEST_ASSERT_TRUE(provider.unregisterProvider("serial.control"));
    TEST_ASSERT_TRUE(provider.catalogGeneration() > beforeUnregisterGeneration);

    const ControlCatalogReadModel snapshot = provider.snapshot(44);
    TEST_ASSERT_EQUAL_UINT32(44, snapshot.stateVersion);
    TEST_ASSERT_EQUAL_UINT32(1, snapshot.contracts.size());
    TEST_ASSERT_EQUAL_STRING("query.control.catalog", snapshot.contracts[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("kernel", snapshot.contracts[0].provider.c_str());
}

void test_control_catalog_query_handler_returns_snapshot_from_provider()
{
    ControlCatalogProvider provider;
    ControlCatalogQueryHandler handler;
    handler.bind(provider);

    TEST_ASSERT_TRUE((provider.registerQueryContract<GetStateQuery, StateReadModel>("serial.control")));

    const QueryResult<ControlCatalogReadModel> result =
        handler.execute(GetControlCatalogQuery{}, PicoLED::QueryContext{
                                                      .source = PicoLED::ControlSource::Module,
                                                      .correlationId = 91,
                                                      .timestampMs = 0,
                                                      .actor = {},
                                                  });

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(91, result.correlationId);
    TEST_ASSERT_EQUAL_UINT32(1, result.response->contracts.size());
    TEST_ASSERT_EQUAL_STRING("query.state.get", result.response->contracts[0].id.c_str());
}

void test_control_request_envelope_reads_payload_object_and_actor()
{
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["kind"] = "command";
    request["id"] = "command.state.apply";
    request["correlationId"] = 11;
    request["actor"] = "serial-test";
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["enabled"] = true;

    const ControlRequestEnvelope envelope = ControlRequestEnvelope::fromJsonObject(request);

    TEST_ASSERT_EQUAL(static_cast<int>(ControlContractKind::Command), static_cast<int>(envelope.kind));
    TEST_ASSERT_EQUAL_STRING("command.state.apply", envelope.id.c_str());
    TEST_ASSERT_EQUAL_UINT32(11, envelope.correlationId);
    TEST_ASSERT_EQUAL_STRING("serial-test", envelope.actor.c_str());
    TEST_ASSERT_FALSE(envelope.payloadJson.empty());
    TEST_ASSERT_NOT_NULL(strstr(envelope.payloadJson.c_str(), "\"enabled\":true"));
}

void test_control_dispatcher_routes_registered_command_and_query_by_kind_and_id()
{
    CommandBus commands;
    QueryBus queries;
    ControlCatalogProvider catalog;
    ControlDispatcher dispatcher;
    ApplyStateCommandHandler commandHandler;
    GetStateQueryHandler queryHandler(commandHandler);

    dispatcher.bind(commands, queries, catalog);

    TEST_ASSERT_TRUE(commands.registerHandler<ApplyStateCommand>("kernel", commandHandler));
    TEST_ASSERT_TRUE((queries.registerHandler<GetStateQuery, StateReadModel>("kernel", queryHandler)));
    TEST_ASSERT_TRUE(catalog.registerCommandContract<ApplyStateCommand>("kernel"));
    TEST_ASSERT_TRUE((catalog.registerQueryContract<GetStateQuery, StateReadModel>("kernel")));
    TEST_ASSERT_TRUE(dispatcher.registerCommand<ApplyStateCommand>("kernel"));
    TEST_ASSERT_TRUE((dispatcher.registerQuery<GetStateQuery, StateReadModel>("kernel")));

    ControlRequestEnvelope commandRequest;
    commandRequest.kind = ControlContractKind::Command;
    commandRequest.id = "command.state.apply";
    commandRequest.correlationId = 51;
    commandRequest.actor = "test";
    commandRequest.payloadJson = R"json({"enabled":true})json";

    const ControlResponseEnvelope commandResponse =
        dispatcher.dispatch(commandRequest, PicoLED::CommandContext{
                                                .source = PicoLED::ControlSource::Serial,
                                                .correlationId = 51,
                                                .timestampMs = 100,
                                                .actor = "test",
                                            });

    TEST_ASSERT_TRUE(commandResponse.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", commandResponse.code.c_str());
    TEST_ASSERT_TRUE(commandResponse.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, *commandResponse.stateVersion);

    ControlRequestEnvelope queryRequest;
    queryRequest.kind = ControlContractKind::Query;
    queryRequest.id = "query.state.get";
    queryRequest.correlationId = 52;
    queryRequest.actor = "test";
    queryRequest.payloadJson = "{}";

    const ControlResponseEnvelope queryResponse =
        dispatcher.dispatch(queryRequest, PicoLED::QueryContext{
                                              .source = PicoLED::ControlSource::Serial,
                                              .correlationId = 52,
                                              .timestampMs = 100,
                                              .actor = "test",
                                          });

    TEST_ASSERT_TRUE(queryResponse.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", queryResponse.code.c_str());
    TEST_ASSERT_NOT_NULL(strstr(queryResponse.payloadJson.c_str(), "\"enabled\":true"));
}

void test_control_dispatcher_exposes_validation_errors_for_command_failures()
{
    CommandBus commands;
    QueryBus queries;
    ControlCatalogProvider catalog;
    ControlDispatcher dispatcher;
    RejectStateCommandHandler commandHandler;

    dispatcher.bind(commands, queries, catalog);

    TEST_ASSERT_TRUE(commands.registerHandler<ApplyStateCommand>("kernel", commandHandler));
    TEST_ASSERT_TRUE(catalog.registerCommandContract<ApplyStateCommand>("kernel"));
    TEST_ASSERT_TRUE(dispatcher.registerCommand<ApplyStateCommand>("kernel"));

    ControlRequestEnvelope commandRequest;
    commandRequest.kind = ControlContractKind::Command;
    commandRequest.id = "command.state.apply";
    commandRequest.correlationId = 53;
    commandRequest.actor = "test";
    commandRequest.payloadJson = R"json({"enabled":true})json";

    const ControlResponseEnvelope commandResponse =
        dispatcher.dispatch(commandRequest, PicoLED::CommandContext{
                                                .source = PicoLED::ControlSource::Serial,
                                                .correlationId = 53,
                                                .timestampMs = 100,
                                                .actor = "test",
                                            });

    TEST_ASSERT_FALSE(commandResponse.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_STATE_DISABLED", commandResponse.code.c_str());
    TEST_ASSERT_EQUAL_UINT32(2, commandResponse.validationErrors.size());
    TEST_ASSERT_EQUAL_STRING("CMD_STATE_DISABLED", commandResponse.validationErrors[0].code.c_str());
    TEST_ASSERT_EQUAL_STRING("CMD_STATE_POLICY", commandResponse.validationErrors[1].code.c_str());
}

void test_control_dispatcher_unregisters_provider_registrations()
{
    CommandBus commands;
    QueryBus queries;
    ControlCatalogProvider catalog;
    ControlDispatcher dispatcher;

    dispatcher.bind(commands, queries, catalog);

    ApplyStateCommandHandler commandHandler;
    TEST_ASSERT_TRUE(commands.registerHandler<ApplyStateCommand>("serial.control", commandHandler));
    TEST_ASSERT_TRUE(catalog.registerCommandContract<ApplyStateCommand>("serial.control"));
    TEST_ASSERT_TRUE(dispatcher.registerCommand<ApplyStateCommand>("serial.control"));
    TEST_ASSERT_TRUE(dispatcher.hasRegistration(ControlContractKind::Command, "command.state.apply"));

    TEST_ASSERT_TRUE(dispatcher.unregisterProvider("serial.control"));
    TEST_ASSERT_FALSE(dispatcher.hasRegistration(ControlContractKind::Command, "command.state.apply"));
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_command_contract_descriptor_infers_schema_and_provider);
    RUN_TEST(test_query_contract_descriptor_infers_request_and_response_schemas);
    RUN_TEST(test_command_response_envelope_uses_new_state_version_and_catalog_generation);
    RUN_TEST(test_command_response_envelope_preserves_full_validation_vector);
    RUN_TEST(test_query_response_envelope_serializes_payload_and_state_version);
    RUN_TEST(test_control_catalog_provider_registers_contracts_and_builds_snapshot);
    RUN_TEST(test_control_catalog_provider_unregisters_provider_and_bumps_generation);
    RUN_TEST(test_control_catalog_query_handler_returns_snapshot_from_provider);
    RUN_TEST(test_control_request_envelope_reads_payload_object_and_actor);
    RUN_TEST(test_control_dispatcher_routes_registered_command_and_query_by_kind_and_id);
    RUN_TEST(test_control_dispatcher_exposes_validation_errors_for_command_failures);
    RUN_TEST(test_control_dispatcher_unregisters_provider_registrations);
    return UNITY_END();
}