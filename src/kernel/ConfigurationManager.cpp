#include "ConfigurationManager.h"

#include <algorithm>
#include <string>
#include <string_view>

#include <LumaLinkPlatform.h>

namespace lumalink
{

namespace
{

[[nodiscard]] bool isPathSeparator(const char value)
{
    return value == '/' || value == '\\';
}

[[nodiscard]] std::string normalizePath(std::string_view path)
{
    std::string normalized(path.begin(), path.end());
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    return normalized;
}

[[nodiscard]] std::string relativeListedPath(std::string_view rootPath, std::string_view entryPath)
{
    std::string normalizedRoot = normalizePath(rootPath);
    while (!normalizedRoot.empty() && normalizedRoot.back() == '/')
    {
        normalizedRoot.pop_back();
    }

    std::string normalizedEntry = normalizePath(entryPath);
    if (!normalizedRoot.empty() && normalizedEntry.starts_with(normalizedRoot))
    {
        normalizedEntry.erase(0, normalizedRoot.size());
        while (!normalizedEntry.empty() && normalizedEntry.front() == '/')
        {
            normalizedEntry.erase(normalizedEntry.begin());
        }
    }

    return normalizedEntry;
}

[[nodiscard]] bool writePayload(lumalink::platform::filesystem::IFileSystem& filesystem, const std::string& path,
                                std::span<const uint8_t> content)
{
    lumalink::platform::filesystem::FileHandle file =
        filesystem.open(path, lumalink::platform::filesystem::FileOpenMode::Write);
    if (!file || file->isDirectory())
    {
        return false;
    }

    const std::size_t bytesWritten =
        content.empty() ? 0 : file->write(lumalink::span<const uint8_t>(content.data(), content.size()));
    const bool writeSucceeded = content.empty() || bytesWritten == content.size();

    file->flush();
    file->close();
    return writeSucceeded;
}

} // namespace

ConfigurationManager::ConfigurationManager(lumalink::platform::filesystem::IFileSystem& filesystem,
                                           const char* configPath)
    : filesystem_(filesystem), configPath_(configPath)
{
}

std::string ConfigurationManager::documentKeyFor(std::string_view rootPath, std::string_view key)
{
    std::string documentKey(rootPath.begin(), rootPath.end());
    while (!documentKey.empty() && documentKey.back() == '/')
    {
        documentKey.pop_back();
    }

    if (!key.empty())
    {
        if (!documentKey.empty())
        {
            documentKey.push_back('/');
        }

        documentKey.append(key.begin(), key.end());
    }

    return documentKey;
}

bool ConfigurationManager::begin()
{
    if (initialized_)
    {
        return true;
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

    lumalink::platform::filesystem::FileHandle file =
        filesystem_.open(path, lumalink::platform::filesystem::FileOpenMode::Read);
    if (!file || file->isDirectory())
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
            const std::size_t bytesRead = file->readBytes(document.content.data(), document.content.size());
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

    if (!writePayload(filesystem_, tempPath, content))
    {
        return false;
    }

    if (filesystem_.exists(finalPath.c_str()) && !filesystem_.remove(finalPath.c_str()))
    {
        const bool fallbackWriteSucceeded = writePayload(filesystem_, finalPath, content);
        (void)filesystem_.remove(tempPath.c_str());
        return fallbackWriteSucceeded;
    }

    if (!filesystem_.rename(tempPath.c_str(), finalPath.c_str()))
    {
        const bool fallbackWriteSucceeded = writePayload(filesystem_, finalPath, content);
        (void)filesystem_.remove(tempPath.c_str());
        return fallbackWriteSucceeded;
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

    const bool listed = filesystem_.list(
        path,
        [&documentKeys, &path](const lumalink::platform::filesystem::DirectoryEntry& entry)
        {
            const std::string relativePath = relativeListedPath(path, entry.path);
            if (!entry.isDirectory && !relativePath.empty())
            {
                documentKeys.push_back(relativePath);
            }

            return true;
        },
        true);

    if (!listed)
    {
        return {};
    }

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

    std::string currentPath;
    std::size_t index = 0;

    if (parentDirectory.size() >= 2 && parentDirectory[1] == ':')
    {
        currentPath = parentDirectory.substr(0, 2);
        index = 2;
        if (index < parentDirectory.size() && isPathSeparator(parentDirectory[index]))
        {
            currentPath.push_back(parentDirectory[index]);
            index += 1;
        }
    }
    else if (!parentDirectory.empty() && isPathSeparator(parentDirectory.front()))
    {
        currentPath.push_back(parentDirectory.front());
        index = 1;
    }

    while (index < parentDirectory.size())
    {
        while (index < parentDirectory.size() && isPathSeparator(parentDirectory[index]))
        {
            if (!currentPath.empty() && !isPathSeparator(currentPath.back()))
            {
                currentPath.push_back(parentDirectory[index]);
            }

            index += 1;
        }

        const std::size_t segmentStart = index;
        while (index < parentDirectory.size() && !isPathSeparator(parentDirectory[index]))
        {
            index += 1;
        }

        if (segmentStart == index)
        {
            continue;
        }

        currentPath.append(parentDirectory, segmentStart, index - segmentStart);
        if (!filesystem_.exists(currentPath.c_str()) && !filesystem_.mkdir(currentPath.c_str()))
        {
            return false;
        }
    }

    return true;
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
} // namespace lumalink
