#include "ConfigurationManager.h"

#include <string>
#include <string_view>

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

} // namespace PicoLED
