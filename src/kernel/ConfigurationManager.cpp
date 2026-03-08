#include "ConfigurationManager.h"

#include <string>

namespace PicoLED
{

ConfigurationManager::ConfigurationManager(FS& filesystem, const char* configPath)
    : filesystem_(filesystem),
      configPath_(configPath)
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

    if (!filesystem_.exists(configPath_))
    {
        initialized_ = filesystem_.mkdir(configPath_);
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

    const String path = moduleFilePath(moduleName);
    if (!filesystem_.exists(path))
    {
        return rootObject;
    }

    File file = filesystem_.open(path, "r");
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
    const String finalPath = moduleFilePath(moduleName);
    const String tempPath = finalPath + ".tmp";

    File tempFile = filesystem_.open(tempPath, "w");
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
        (void)filesystem_.remove(tempPath);
        return false;
    }

    if (filesystem_.exists(finalPath) && !filesystem_.remove(finalPath))
    {
        (void)filesystem_.remove(tempPath);
        return false;
    }

    if (!filesystem_.rename(tempPath, finalPath))
    {
        (void)filesystem_.remove(tempPath);
        return false;
    }

    return true;
}

String ConfigurationManager::moduleFilePath(const char* moduleName) const
{
    String path = configPath_;
    if (!path.endsWith("/"))
    {
        path += "/";
    }

    path += moduleName;
    path += ".json";
    return path;
}

} // namespace PicoLED
