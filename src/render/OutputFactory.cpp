#include "render/OutputFactory.h"

#include <optional>
#include <sstream>
#include <string_view>
#include <utility>

#include "render/OutputJson.h"
#include "observability/Logger.h"

namespace lumalink
{

namespace
{

[[nodiscard]] std::string makeOutputReadModelSchema(const std::string_view outputSchema)
{
    std::string schema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","output"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"output":)json";
    schema.append(outputSchema.data(), outputSchema.size());
    schema += R"json(}})json";
    return schema;
}

[[nodiscard]] std::string escapeSchemaString(const std::string_view value)
{
    std::string escaped;
    escaped.reserve(value.size());

    for (const char ch : value)
    {
        switch (ch)
        {
            case '\\':
                escaped += "\\\\";
                break;
            case '"':
                escaped += "\\\"";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += ch;
                break;
        }
    }

    return escaped;
}

[[nodiscard]] std::string_view propertyTypeName(const OutputTypePropertyKind kind)
{
    switch (kind)
    {
        case OutputTypePropertyKind::Boolean:
            return "boolean";
        case OutputTypePropertyKind::Integer:
            return "integer";
        case OutputTypePropertyKind::Object:
            return "object";
        case OutputTypePropertyKind::Array:
            return "array";
        case OutputTypePropertyKind::String:
        default:
            return "string";
    }
}

[[nodiscard]] std::string buildPropertySchema(const OutputTypePropertyMetadata& property)
{
    if (property.schemaOverride.has_value())
    {
        std::string schema(*property.schemaOverride);

        if ((!property.title.has_value() && !property.description.has_value()) || schema.empty() ||
            schema.front() != '{')
        {
            return schema;
        }

        std::string prefix;
        if (property.title.has_value())
        {
            prefix += "\"title\":\"";
            prefix += escapeSchemaString(*property.title);
            prefix += '\"';
        }

        if (property.description.has_value())
        {
            if (!prefix.empty())
            {
                prefix += ',';
            }

            prefix += "\"description\":\"";
            prefix += escapeSchemaString(*property.description);
            prefix += '\"';
        }

        if (prefix.empty())
        {
            return schema;
        }

        if (schema.size() == 2 && schema == "{}")
        {
            return std::string("{") + prefix + '}';
        }

        return std::string("{") + prefix + ',' + schema.substr(1);
    }

    std::string schema = std::string("{\"type\":\"") + std::string(propertyTypeName(property.kind)) + "\"";
    if (property.title.has_value())
    {
        schema += ",\"title\":\"";
        schema += escapeSchemaString(*property.title);
        schema += '\"';
    }

    if (property.description.has_value())
    {
        schema += ",\"description\":\"";
        schema += escapeSchemaString(*property.description);
        schema += '\"';
    }

    if (property.constValue.has_value())
    {
        schema += ",\"const\":\"";
        schema += escapeSchemaString(*property.constValue);
        schema += '\"';
    }

    if (!property.enumValues.empty())
    {
        schema += ",\"enum\":[";
        for (std::size_t index = 0; index < property.enumValues.size(); ++index)
        {
            if (index > 0)
            {
                schema += ',';
            }

            schema += '\"';
            schema += escapeSchemaString(property.enumValues[index]);
            schema += '\"';
        }
        schema += ']';
    }

    if (property.minimum.has_value())
    {
        schema += ",\"minimum\":";
        schema += std::to_string(*property.minimum);
    }

    if (property.maximum.has_value())
    {
        schema += ",\"maximum\":";
        schema += std::to_string(*property.maximum);
    }

    schema += '}';
    return schema;
}

[[nodiscard]] std::string buildDescriptorSchema(const OutputTypeDescriptor& descriptor)
{
    std::string schema = std::string("{\"type\":\"object\",\"description\":\"") +
                         escapeSchemaString(descriptor.description()) + "\",\"properties\":{";

    bool appendedProperty = false;
    bool appendedRequired = false;
    std::string required = "\"required\":[";

    for (const OutputTypePropertyMetadata& property : descriptor.metadata().properties)
    {
        OutputTypePropertyMetadata resolvedProperty = property;
        if (!resolvedProperty.constValue.has_value() && (resolvedProperty.key == "tp" || resolvedProperty.key == "drv"))
        {
            resolvedProperty.constValue = std::string(descriptor.type());
        }

        if (appendedProperty)
        {
            schema += ',';
        }

        schema += '\"';
        schema += escapeSchemaString(property.key);
        schema += "\":";
        schema += buildPropertySchema(resolvedProperty);
        appendedProperty = true;

        if (resolvedProperty.required)
        {
            if (appendedRequired)
            {
                required += ',';
            }

            required += '\"';
            required += escapeSchemaString(resolvedProperty.key);
            required += '\"';
            appendedRequired = true;
        }
    }

    required += ']';
    if (appendedRequired)
    {
        schema += "},";
        schema += required;
        schema += '}';
        return schema;
    }

    schema += "}}";
    return schema;
}

} // namespace

OutputFactory::OutputFactory(Logger* logger) : logger_(logger)
{
}

bool OutputFactory::registerOutputType(OutputTypeDescriptor& descriptor)
{
    if (descriptor.type().empty())
    {
        return false;
    }

    const auto [_, inserted] = builders_.emplace(std::string(descriptor.type()), descriptor);
    if (!inserted && logger_ != nullptr)
    {
        logger_->warn("Output descriptor already registered for type", std::string("render:output-factory"));
    }

    return inserted;
}

void OutputFactory::clearDescriptors()
{
    builders_.clear();
}

const OutputTypeDescriptor* OutputFactory::findDescriptor(JsonObjectConst config) const
{
    const OutputTypeDescriptor* match = nullptr;

    for (const auto& [_, descriptorRef] : builders_)
    {
        const OutputTypeDescriptor& descriptor = descriptorRef.get();
        if (!descriptor.matches(config))
        {
            continue;
        }

        if (match != nullptr)
        {
            return nullptr;
        }

        match = &descriptor;
    }

    return match;
}

std::optional<MessageDispatchError> OutputFactory::validateConfig(JsonObjectConst config) const
{
    const OutputTypeDescriptor* descriptor = findDescriptor(config);
    if (descriptor == nullptr)
    {
        return MessageDispatchError::failed(0, std::string(OutputErrorCode::BuilderNotFound),
                                            "No output descriptor matches the configured properties");
    }

    return descriptor->validate(config);
}

std::unique_ptr<lw::IPixelBus<lw::Color>> OutputFactory::buildBus(JsonObjectConst config) const
{
    const std::string_view key = outputKey(config);
    const OutputTypeDescriptor* descriptor = findDescriptor(config);
    if (descriptor == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->warn("No output descriptor matches the configured properties",
                          std::string("render:output-factory"));
        }

        return nullptr;
    }

    const std::optional<MessageDispatchError> validationError = descriptor->validate(config);
    if (validationError.has_value())
    {
        if (logger_ != nullptr)
        {
            logger_->warn(std::string("Output validation failed for '") + std::string(key) +
                              "': " + validationError->message,
                          std::string("render:output-factory"));
        }

        return nullptr;
    }

    return descriptor->build(config);
}

std::string OutputFactory::catalogOutputConfigSchema() const
{
    std::string schema = R"json({"oneOf":[)json";
    bool appendedDescriptor = false;

    for (const auto& [_, descriptorRef] : builders_)
    {
        if (appendedDescriptor)
        {
            schema += ',';
        }

        schema += buildDescriptorSchema(descriptorRef.get());
        appendedDescriptor = true;
    }

    if (!appendedDescriptor)
    {
        return R"json({"type":"object"})json";
    }

    schema += R"json(]})json";
    return schema;
}

std::string OutputFactory::catalogOutputReadModelSchema() const
{
    return makeOutputReadModelSchema(catalogOutputConfigSchema());
}

std::vector<const OutputTypeDescriptor*> OutputFactory::descriptors() const
{
    std::vector<const OutputTypeDescriptor*> descriptors;
    descriptors.reserve(builders_.size());

    for (const auto& [_, descriptorRef] : builders_)
    {
        descriptors.push_back(&descriptorRef.get());
    }

    return descriptors;
}

} // namespace lumalink
