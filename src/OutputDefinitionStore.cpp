#include "OutputDefinitionStore.h"

#include <utility>

namespace
{

constexpr std::string_view OutputsDirectoryKey = "rendering/outputs";

} // namespace

namespace lumalink
{

OutputDefinitionStore::OutputDefinitionStore(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

bool OutputDefinitionStore::begin()
{
    return migrateLegacyDocument();
}

std::vector<OutputDefinition> OutputDefinitionStore::list() const
{
    std::vector<OutputDefinition> outputs;
    const std::vector<std::string> keys = listedKeys();
    outputs.reserve(keys.size());

    for (const std::string& key : keys)
    {
        const std::optional<OutputDefinition> output = findByKey(key);
        if (output.has_value())
        {
            outputs.push_back(*output);
        }
    }

    return outputs;
}

std::optional<OutputDefinition> OutputDefinitionStore::findByKey(const std::string_view outputKey) const
{
    if (outputKey.empty())
    {
        return std::nullopt;
    }

    return configurationManager_.readDocumentModel<OutputDefinition, OutputDefinitionSpec>(documentKey(outputKey));
}

bool OutputDefinitionStore::contains(const std::string_view outputKey) const
{
    return findByKey(outputKey).has_value();
}

bool OutputDefinitionStore::upsert(OutputDefinition outputDefinition)
{
    if (outputDefinition.key.empty())
    {
        return false;
    }

    return configurationManager_.writeDocumentModel<OutputDefinition, OutputDefinitionSpec>(
        documentKey(outputDefinition.key), outputDefinition);
}

bool OutputDefinitionStore::remove(const std::string_view outputKey)
{
    if (outputKey.empty() || !contains(outputKey))
    {
        return false;
    }

    return configurationManager_.removeDocumentModel(documentKey(outputKey));
}

std::string OutputDefinitionStore::documentKey(const std::string_view outputKey) const
{
    return std::string(OutputsDirectoryKey) + "/" + std::string(outputKey);
}

std::vector<std::string> OutputDefinitionStore::listedKeys() const
{
    std::vector<std::string> keys;
    for (const std::string& listedDocument : configurationManager_.listDocuments(OutputsDirectoryKey))
    {
        if (listedDocument.ends_with(".tmp"))
        {
            continue;
        }

        const std::string_view strippedKey = ConfigurationManager::stripExtension(listedDocument);
        if (!strippedKey.empty())
        {
            keys.push_back(std::string(strippedKey));
        }
    }

    return keys;
}

bool OutputDefinitionStore::migrateLegacyDocument()
{
    const std::optional<OutputsConfig> legacyConfig =
        configurationManager_.readDocumentModel<OutputsConfig, OutputsConfigDocumentSpec>(OutputsDirectoryKey);
    if (!legacyConfig.has_value())
    {
        return true;
    }

    if (listedKeys().empty())
    {
        for (const OutputDefinition& output : legacyConfig->outputs)
        {
            if (!configurationManager_.writeDocumentModel<OutputDefinition, OutputDefinitionSpec>(
                    documentKey(output.key), output))
            {
                return false;
            }
        }
    }

    return configurationManager_.removeDocumentModel(OutputsDirectoryKey);
}

} // namespace lumalink