#include <string>

#include <unity.h>

#include "control/ControlSupport.h"

using PicoLED::CommandResult;
using PicoLED::ControlContractKind;
using PicoLED::ControlResponseEnvelope;
using PicoLED::makeCommandContractDescriptor;
using PicoLED::makeCommandResponseEnvelope;
using PicoLED::makeQueryContractDescriptor;
using PicoLED::makeQueryResponseEnvelope;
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
    const ControlResponseEnvelope envelope = makeCommandResponseEnvelope(result, 22, 9);

    TEST_ASSERT_TRUE(envelope.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", envelope.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Applied", envelope.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(41, envelope.correlationId);
    TEST_ASSERT_TRUE(envelope.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(4, *envelope.stateVersion);
    TEST_ASSERT_TRUE(envelope.renderAppliedStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(22, *envelope.renderAppliedStateVersion);
    TEST_ASSERT_TRUE(envelope.catalogGeneration.has_value());
    TEST_ASSERT_EQUAL_UINT32(9, *envelope.catalogGeneration);
    TEST_ASSERT_TRUE(envelope.payloadJson.empty());
}

void test_query_response_envelope_serializes_payload_and_state_version()
{
    StateReadModel model;
    model.stateVersion = 17;
    model.enabled = true;

    const QueryResult<StateReadModel> result = QueryResult<StateReadModel>::success(model, 73, "Snapshot");
    const ControlResponseEnvelope envelope = makeQueryResponseEnvelope(result, 12, 88);

    TEST_ASSERT_TRUE(envelope.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", envelope.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Snapshot", envelope.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(73, envelope.correlationId);
    TEST_ASSERT_TRUE(envelope.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(17, *envelope.stateVersion);
    TEST_ASSERT_TRUE(envelope.catalogGeneration.has_value());
    TEST_ASSERT_EQUAL_UINT32(12, *envelope.catalogGeneration);
    TEST_ASSERT_TRUE(envelope.renderAppliedStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(88, *envelope.renderAppliedStateVersion);
    TEST_ASSERT_FALSE(envelope.payloadJson.empty());
    TEST_ASSERT_NOT_NULL(strstr(envelope.payloadJson.c_str(), "\"stateVersion\":17"));
    TEST_ASSERT_NOT_NULL(strstr(envelope.payloadJson.c_str(), "\"enabled\":true"));
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_command_contract_descriptor_infers_schema_and_provider);
    RUN_TEST(test_query_contract_descriptor_infers_request_and_response_schemas);
    RUN_TEST(test_command_response_envelope_uses_new_state_version_and_catalog_generation);
    RUN_TEST(test_query_response_envelope_serializes_payload_and_state_version);
    return UNITY_END();
}