#include "ConfigurationManager.h"

#include <algorithm>
#include <string>
#include <string_view>

namespace PicoLED
{

ConfigurationManager::ConfigurationManager(IFileSystem& filesystem, const char* configPath)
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

    FileHandle file = filesystem_.open(path, FileOpenMode::Read);
    if (!file || !file->valid())
    {
        return ConfigDocument{};
    }

    ConfigDocument document;
    document.exists = true;

    const std::optional<std::size_t> fileSize = file->size();
    if (fileSize.has_value())
    {
        document.content.resize(*fileSize);
        if (*fileSize > 0)
        {
            const std::size_t bytesRead = file->read(document.content);
            document.content.resize(bytesRead);
        }
    }

    file->close();
    return document;
}

bool ConfigurationManager::writeDocument(std::string_view documentKey, std::span<const uint8_t> content)
{
    if (!ensureParentDirectory(documentKey))
    {
        return false;
    }

    const std::string finalPath = documentPath(documentKey);
    const std::string tempPath = finalPath + ".tmp";

    FileHandle tempFile = filesystem_.open(tempPath, FileOpenMode::Write);
    if (!tempFile || !tempFile->valid())
    {
        return false;
    }

    const std::size_t bytesWritten = content.empty() ? 0 : tempFile->write(content);
    const bool writeSucceeded = content.empty() || bytesWritten == content.size();

    tempFile->flush();
    tempFile->close();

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

std::vector<std::string> ConfigurationManager::listDocuments(std::string_view directoryKey) const
{
    std::vector<std::string> documentKeys;
    const std::string path = documentPath(directoryKey);
    if (!filesystem_.exists(path.c_str()))
    {
        return documentKeys;
    }

    FileHandle directory = filesystem_.open(path, FileOpenMode::Read);
    if (!directory || !directory->valid() || !directory->isDirectory())
    {
        return documentKeys;
    }

    while (!directoryKey.empty() && (directoryKey.front() == '/' || directoryKey.front() == '\\'))
    {
        directoryKey.remove_prefix(1);
    }

    while (!directoryKey.empty() && (directoryKey.back() == '/' || directoryKey.back() == '\\'))
    {
        directoryKey.remove_suffix(1);
    }

    collectDocumentKeys(*directory, {}, documentKeys);
    std::sort(documentKeys.begin(), documentKeys.end());
    return documentKeys;
}

bool ConfigurationManager::ensureParentDirectory(std::string_view documentKey)
{
    const std::string finalPath = documentPath(documentKey);
    const std::string::size_type separatorIndex = finalPath.find_last_of("/\\");
    if (separatorIndex == std::string::npos)
    {
        return true;
    }

    const std::string parentDirectory = finalPath.substr(0, separatorIndex);
    if (parentDirectory.empty() || filesystem_.exists(parentDirectory.c_str()))
    {
        return true;
    }

    return filesystem_.mkdir(parentDirectory.c_str());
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

void ConfigurationManager::collectDocumentKeys(IFile& directory, std::string_view relativePrefix,
                                               std::vector<std::string>& documentKeys) const
{
    for (FileHandle entry = directory.openNextFile(); entry != nullptr && entry->valid();
         entry = directory.openNextFile())
    {
        std::string entryName = entry->name();
        const std::string::size_type separatorIndex = entryName.find_last_of("/\\");
        if (separatorIndex != std::string::npos)
        {
            entryName.erase(0, separatorIndex + 1);
        }

        if (entryName.empty())
        {
            continue;
        }

        std::string childKey;
        if (!relativePrefix.empty())
        {
            childKey.assign(relativePrefix.begin(), relativePrefix.end());
            childKey += '/';
        }

        childKey += entryName;

        if (entry->isDirectory())
        {
            collectDocumentKeys(*entry, childKey, documentKeys);
            continue;
        }

        documentKeys.push_back(std::move(childKey));
    }
}

} // namespace PicoLED
