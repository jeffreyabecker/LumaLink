#include "ConfigurationManager.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace PicoLED
{

ConfigurationManager::ConfigurationManager(FS& filesystem, const char* configPath)
    : filesystem_(filesystem), configPath_(configPath)
{
}

bool ConfigurationManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!filesystem_.begin())
    {
        return false;
    }

    if (!filesystem_.exists(configPath_.c_str()))
    {
        initialized_ = filesystem_.mkdir(configPath_.c_str());
        return initialized_;
    }

    initialized_ = true;
    return true;
}

bool ConfigurationManager::ready() const
{
    return initialized_;
}

ConfigDocument ConfigurationManager::readDocument(std::string_view documentKey)
{
    const std::string path = documentPath(documentKey);
    if (!filesystem_.exists(path.c_str()))
    {
        return ConfigDocument{};
    }

    File file = filesystem_.open(path.c_str(), "r");
    if (!file)
    {
        return ConfigDocument{};
    }

    ConfigDocument document;
    document.exists = true;

    const size_t fileSize = static_cast<size_t>(file.size());
    document.content.resize(fileSize);
    if (fileSize > 0)
    {
        const size_t bytesRead = file.readBytes(reinterpret_cast<char*>(document.content.data()), fileSize);
        document.content.resize(bytesRead);
    }

    file.close();
    return document;
}

//TODO: guard fs operations
JsonObject ConfigurationManager::read(const char* moduleName)
{
    doc_.clear();
    JsonObject rootObject = doc_.to<JsonObject>();

    const ConfigDocument document = readDocument(std::string(moduleName) + ".json");
    if (!document.exists)
    {
        return rootObject;
    }

    DeserializationError error = deserializeJson(doc_, document.content.data(), document.content.size());
    if (error)
    {
        doc_.clear();
        return doc_.to<JsonObject>();
    }

    JsonObject parsedRoot = doc_.as<JsonObject>();
    if (parsedRoot.isNull())
    {
        doc_.clear();
        return doc_.to<JsonObject>();
    }

    return parsedRoot;
}

bool ConfigurationManager::writeDocument(std::string_view documentKey, std::span<const uint8_t> content)
{
    const std::string finalPath = documentPath(documentKey);
    const std::string tempPath = finalPath + ".tmp";

    File tempFile = filesystem_.open(tempPath.c_str(), "w");
    if (!tempFile)
    {
        return false;
    }

    const size_t bytesWritten = content.empty() ? 0 : tempFile.write(content.data(), content.size());
    const bool writeSucceeded = content.empty() || bytesWritten == content.size();

    tempFile.flush();
    tempFile.close();

    if (!writeSucceeded)
    {
        (void)filesystem_.remove(tempPath.c_str());
        return false;
    }

    if (filesystem_.exists(finalPath.c_str()) && !filesystem_.remove(finalPath.c_str()))
    {
        (void)filesystem_.remove(tempPath.c_str());
        return false;
    }

    if (!filesystem_.rename(tempPath.c_str(), finalPath.c_str()))
    {
        (void)filesystem_.remove(tempPath.c_str());
        return false;
    }

    return true;
}

bool ConfigurationManager::write(const char* moduleName, JsonObject moduleConfig)
{
    std::vector<uint8_t> content(measureJson(moduleConfig) + 1);
    const size_t bytesWritten = serializeJson(moduleConfig, content.data(), content.size());
    if (bytesWritten == 0)
    {
        return false;
    }

    content.resize(bytesWritten);
    return writeDocument(std::string(moduleName) + ".json", std::span<const uint8_t>(content.data(), content.size()));
}

bool ConfigurationManager::removeDocument(std::string_view documentKey)
{
    const std::string path = documentPath(documentKey);
    if (!filesystem_.exists(path.c_str()))
    {
        return true;
    }

    return filesystem_.remove(path.c_str());
}

std::string ConfigurationManager::documentPath(std::string_view documentKey) const
{
    std::string path = configPath_;
    if (path.empty() || path.back() != '/')
    {
        path += '/';
    }

    while (!documentKey.empty() && (documentKey.front() == '/' || documentKey.front() == '\\'))
    {
        documentKey.remove_prefix(1);
    }

    path.append(documentKey.begin(), documentKey.end());
    return path;
}

std::string ConfigurationManager::moduleFilePath(const char* moduleName) const
{
    return documentPath(std::string(moduleName) + ".json");
}

} // namespace PicoLED
