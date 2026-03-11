#include "ConfigurationManager.h"

#include <string>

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
//TODO: guard fs operations
JsonObject ConfigurationManager::read(const char* moduleName)
{
    doc_.clear();
    JsonObject rootObject = doc_.to<JsonObject>();

    const std::string path = moduleFilePath(moduleName);
    if (!filesystem_.exists(path.c_str()))
    {
        return rootObject;
    }

    File file = filesystem_.open(path.c_str(), "r");
    if (!file)
    {
        doc_.clear();
        return doc_.to<JsonObject>();
    }

#if defined(NATIVE_BUILD)
    const std::string content = file.readString();
    DeserializationError error = deserializeJson(doc_, content.c_str());
#else
    DeserializationError error = deserializeJson(doc_, file);
#endif
    file.close();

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

bool ConfigurationManager::write(const char* moduleName, JsonObject moduleConfig)
{
    const std::string finalPath = moduleFilePath(moduleName);
    const std::string tempPath = finalPath + ".tmp";

    File tempFile = filesystem_.open(tempPath.c_str(), "w");
    if (!tempFile)
    {
        return false;
    }

#if defined(NATIVE_BUILD)
    std::string content;
    const size_t bytesWritten = serializeJson(moduleConfig, content);
    const bool writeSucceeded = tempFile.write(content) == bytesWritten;
#else
    const size_t bytesWritten = serializeJson(moduleConfig, tempFile);
    const bool writeSucceeded = true;
#endif
    tempFile.flush();
    tempFile.close();

    if (bytesWritten == 0 || !writeSucceeded)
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

std::string ConfigurationManager::moduleFilePath(const char* moduleName) const
{
    std::string path = configPath_;
    if (path.empty() || path.back() != '/')
    {
        path += '/';
    }

    path += moduleName;
    path += ".json";
    return path;
}

} // namespace PicoLED
