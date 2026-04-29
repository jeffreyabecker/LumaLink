#include "ConfigurationManager.h"

#include <algorithm>
#include <string>
#include <string_view>

#include <LumaLinkPlatform.h>

namespace lumalink
{

namespace
{

static constexpr std::string_view ConfigScopeRoot = "config";

std::unique_ptr<lumalink::platform::filesystem::IFileSystem>
createScopedConfigFilesystem(lumalink::platform::filesystem::IFileSystem& filesystem)
{
    const std::string absoluteConfigRoot =
        std::string(lumalink::platform::filesystem::PathUtility::join("/", ConfigScopeRoot));
    (void)filesystem.ensureDirectory(absoluteConfigRoot);

    if (std::unique_ptr<lumalink::platform::filesystem::IFileSystem> scoped = filesystem.getScoped(absoluteConfigRoot))
    {
        return scoped;
    }

    const std::string normalizedConfigRoot = filesystem.normalizePath(ConfigScopeRoot);
    (void)filesystem.ensureDirectory(normalizedConfigRoot);
    return filesystem.getScoped(normalizedConfigRoot);
}

std::string relativeListedPath(std::string_view rootPath, std::string_view entryPath)
{
    std::string normalizedEntry = lumalink::platform::filesystem::PathUtility::join(
        "/", lumalink::platform::filesystem::PathUtility::makeRelative(entryPath, "/"));
    std::string normalizedRoot = lumalink::platform::filesystem::PathUtility::join(
        "/", lumalink::platform::filesystem::PathUtility::makeRelative(rootPath, "/"));
    while (!normalizedRoot.empty() && normalizedRoot.back() == '/')
    {
        normalizedRoot.pop_back();
    }

    return std::string(lumalink::platform::filesystem::PathUtility::makeRelative(normalizedEntry, normalizedRoot));
}

bool writePayload(lumalink::platform::filesystem::IFileSystem& filesystem, const std::string& path,
                  std::span<const uint8_t> content)
{
    lumalink::platform::filesystem::FileHandle file =
        filesystem.open(path, lumalink::platform::filesystem::FileOpenMode::Write);
    if (!file || file->isDirectory())
    {
        return false;
    }

    const std::size_t bytesWritten =
        content.empty() ? 0 : file->write(std::span<const uint8_t>(content.data(), content.size()));
    const bool writeSucceeded = content.empty() || bytesWritten == content.size();

    file->flush();
    file->close();
    return writeSucceeded;
}

} // namespace

ConfigurationManager::ConfigurationManager(lumalink::platform::filesystem::IFileSystem& filesystem)
    : filesystem_(createScopedConfigFilesystem(filesystem))
{
}

std::optional<std::vector<uint8_t>> ConfigurationManager::readDocument(std::string_view documentKey) const
{
    const std::string path = documentPath(documentKey);
    if (!filesystem_->exists(path.c_str()))
    {
        return std::nullopt;
    }

    lumalink::platform::filesystem::FileHandle file =
        filesystem_->open(path, lumalink::platform::filesystem::FileOpenMode::Read);
    if (!file || file->isDirectory())
    {
        return std::nullopt;
    }

    std::vector<uint8_t> content;

    const std::optional<std::size_t> fileSize = file->size();
    if (fileSize.has_value())
    {
        content.resize(*fileSize);
        if (*fileSize > 0)
        {
            const std::size_t bytesRead = file->readBytes(content.data(), content.size());
            content.resize(bytesRead);
        }
    }

    file->close();
    return content;
}

bool ConfigurationManager::writeDocument(std::string_view documentKey, std::span<const uint8_t> content)
{
    if (!ensureParentDirectory(documentKey))
    {
        return false;
    }

    const std::string finalPath = documentPath(documentKey);
    const std::string tempPath = finalPath + ".tmp";

    if (!writePayload(*filesystem_, tempPath, content))
    {
        return false;
    }

    if (filesystem_->exists(finalPath.c_str()) && !filesystem_->remove(finalPath.c_str()))
    {
        const bool fallbackWriteSucceeded = writePayload(*filesystem_, finalPath, content);
        (void)filesystem_->remove(tempPath.c_str());
        return fallbackWriteSucceeded;
    }

    if (!filesystem_->rename(tempPath.c_str(), finalPath.c_str()))
    {
        const bool fallbackWriteSucceeded = writePayload(*filesystem_, finalPath, content);
        (void)filesystem_->remove(tempPath.c_str());
        return fallbackWriteSucceeded;
    }

    return true;
}

bool ConfigurationManager::removeDocument(std::string_view documentKey)
{
    const std::string path = documentPath(documentKey);
    if (!filesystem_->exists(path.c_str()))
    {
        return true;
    }

    return filesystem_->remove(path.c_str());
}

std::vector<std::string> ConfigurationManager::listDocuments(std::string_view directoryKey) const
{
    std::vector<std::string> documentKeys;
    const std::string path = documentPath(directoryKey);
    if (!filesystem_->exists(path.c_str()))
    {
        return documentKeys;
    }

    const bool listed = filesystem_->list(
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
bool ConfigurationManager::exists(std::string_view documentKey) const
{
    const std::string path = documentPath(documentKey);
    bool result = filesystem_->exists(path.c_str());
    return result;
}
bool ConfigurationManager::ensureParentDirectory(std::string_view documentKey)
{
    const std::string finalPath = documentPath(documentKey);
    const std::string_view parentDirectory = lumalink::platform::filesystem::PathUtility::getDirName(finalPath);
    if (parentDirectory.empty())
    {
        return true;
    }

    return filesystem_->ensureDirectory(parentDirectory);
}

std::string ConfigurationManager::documentPath(std::string_view documentKey) const
{
    const std::string normalizedKey = filesystem_->normalizePath(documentKey);
    return std::string(lumalink::platform::filesystem::PathUtility::join(
        "/", lumalink::platform::filesystem::PathUtility::makeRelative(normalizedKey, "/")));
}
} // namespace lumalink
