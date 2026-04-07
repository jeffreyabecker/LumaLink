#include "kernel/PresetValueStore.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include <LumaLinkPlatform.h>

namespace lumalink
{

namespace
{

[[nodiscard]] bool isPathSeparator(const char value)
{
    return value == '/' || value == '\\';
}

} // namespace

PresetValueStore::PresetValueStore(lumalink::platform::filesystem::IFileSystem& filesystem) : filesystem_(filesystem)
{
}

bool PresetValueStore::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!ensureStoreDirectory())
    {
        return false;
    }

    initialized_ = true;
    return true;
}

bool PresetValueStore::ready() const
{
    return initialized_;
}

uint32_t PresetValueStore::stateVersion() const
{
    return stateVersion_;
}

std::vector<std::string> PresetValueStore::keys(const std::string_view startsWith) const
{
    if (!initialized_)
    {
        return {};
    }

    std::vector<std::string> storedKeys;
    const std::string storePath = documentPathFor(StoreRoot, {});
    if (!filesystem_.exists(storePath.c_str()))
    {
        return storedKeys;
    }

    const bool listed = filesystem_.list(
        storePath,
        [&storedKeys, &storePath, startsWith](const lumalink::platform::filesystem::DirectoryEntry& entry)
        {
            const std::string relativePath = relativeListedPath(storePath, entry.path);
            if (entry.isDirectory || relativePath.empty())
            {
                return true;
            }

            if (!startsWith.empty() && !std::string_view(relativePath).starts_with(startsWith))
            {
                return true;
            }

            storedKeys.push_back(relativePath);
            return true;
        },
        true);

    if (!listed)
    {
        return {};
    }

    std::sort(storedKeys.begin(), storedKeys.end());
    for (auto iterator = storedKeys.begin(); iterator != storedKeys.end();)
    {
        if (!getValue(*iterator).has_value())
        {
            iterator = storedKeys.erase(iterator);
            continue;
        }

        ++iterator;
    }

    return storedKeys;
}

std::optional<std::string> PresetValueStore::getValue(std::string_view key) const
{
    if (!initialized_ || validateKey(key).has_value())
    {
        return std::nullopt;
    }

    const std::string documentPath = documentPathFor(key);
    if (!filesystem_.exists(documentPath.c_str()))
    {
        return std::nullopt;
    }

    lumalink::platform::filesystem::FileHandle file =
        filesystem_.open(documentPath, lumalink::platform::filesystem::FileOpenMode::Read);
    if (!file || file->isDirectory())
    {
        return std::nullopt;
    }

    std::vector<uint8_t> content;
    const std::optional<std::size_t> fileSize = file->size();
    if (fileSize.has_value())
    {
        content.resize(*fileSize);
        if (*fileSize > 0U)
        {
            const std::size_t bytesRead = file->readBytes(content.data(), content.size());
            content.resize(bytesRead);
        }
    }

    file->close();

    return std::string(content.begin(), content.end());
}

bool PresetValueStore::setValue(std::string_view key, std::string_view value)
{
    if (!initialized_ || validateKey(key).has_value() || value.size() > MaxValueBytes)
    {
        return false;
    }

    const std::vector<uint8_t> content(value.begin(), value.end());
    const std::string finalPath = documentPathFor(key);
    if (!ensureParentDirectory(finalPath))
    {
        return false;
    }

    const std::string tempPath = finalPath + ".tmp";
    lumalink::platform::filesystem::FileHandle tempFile =
        filesystem_.open(tempPath, lumalink::platform::filesystem::FileOpenMode::Write);
    if (!tempFile || tempFile->isDirectory())
    {
        return false;
    }

    const std::size_t bytesWritten =
        content.empty() ? 0U : tempFile->write(lumalink::span<const uint8_t>(content.data(), content.size()));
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

    stateVersion_ += 1;
    return true;
}

bool PresetValueStore::removeValue(std::string_view key)
{
    if (!initialized_ || validateKey(key).has_value())
    {
        return false;
    }

    const std::string path = documentPathFor(key);
    const bool existed = filesystem_.exists(path.c_str());
    if (existed && !filesystem_.remove(path.c_str()))
    {
        return false;
    }

    if (existed)
    {
        stateVersion_ += 1;
    }

    return true;
}

std::optional<std::string> PresetValueStore::validateKey(std::string_view key)
{
    if (key.empty())
    {
        return std::string("Preset key must not be empty");
    }

    if (key.size() > MaxKeyLength)
    {
        return std::string("Preset key exceeds the maximum length");
    }

    if (key.front() == '/' || key.front() == '\\' || key.back() == '/' || key.back() == '\\')
    {
        return std::string("Preset key must not begin or end with a path separator");
    }

    std::size_t segmentStart = 0;
    while (segmentStart < key.size())
    {
        const std::size_t separatorIndex = key.find('/', segmentStart);
        const std::size_t segmentEnd = separatorIndex == std::string_view::npos ? key.size() : separatorIndex;
        const std::string_view segment = key.substr(segmentStart, segmentEnd - segmentStart);

        if (segment.empty())
        {
            return std::string("Preset key must not contain empty path segments");
        }

        if (segment == "." || segment == "..")
        {
            return std::string("Preset key must not contain '.' or '..' segments");
        }

        for (const char character : segment)
        {
            if (!isAllowedSegmentCharacter(character))
            {
                return std::string("Preset key contains unsupported characters");
            }
        }

        if (separatorIndex == std::string_view::npos)
        {
            break;
        }

        segmentStart = separatorIndex + 1;
    }

    return std::nullopt;
}

bool PresetValueStore::isAllowedSegmentCharacter(const char character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9') || character == '.' || character == '_' || character == '-';
}

std::string PresetValueStore::normalizePath(std::string_view path)
{
    std::string normalized(path.begin(), path.end());
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    return normalized;
}

std::string PresetValueStore::relativeListedPath(std::string_view rootPath, std::string_view entryPath)
{
    std::string normalizedRoot = normalizePath(rootPath);
    while (!normalizedRoot.empty() && normalizedRoot.back() == '/')
    {
        normalizedRoot.pop_back();
    }

    std::string normalizedEntry = normalizePath(entryPath);
    if (!normalizedRoot.empty())
    {
        std::size_t rootIndex = std::string::npos;
        std::size_t searchIndex = 0;
        while (true)
        {
            const std::size_t candidateIndex = normalizedEntry.find(normalizedRoot, searchIndex);
            if (candidateIndex == std::string::npos)
            {
                break;
            }

            const std::size_t candidateEnd = candidateIndex + normalizedRoot.size();
            const bool beforeBoundary = candidateIndex == 0 || normalizedEntry[candidateIndex - 1] == '/';
            const bool afterBoundary = candidateEnd == normalizedEntry.size() || normalizedEntry[candidateEnd] == '/';
            if (beforeBoundary && afterBoundary)
            {
                rootIndex = candidateIndex;
                break;
            }

            searchIndex = candidateIndex + 1;
        }

        if (rootIndex != std::string::npos)
        {
            normalizedEntry.erase(0, rootIndex + normalizedRoot.size());
        }

        while (!normalizedEntry.empty() && normalizedEntry.front() == '/')
        {
            normalizedEntry.erase(normalizedEntry.begin());
        }
    }

    return normalizedEntry;
}

std::string PresetValueStore::documentPathFor(std::string_view key)
{
    return documentPathFor(StoreRoot, key);
}

std::string PresetValueStore::documentPathFor(std::string_view rootPath, std::string_view key)
{
    std::string documentKey(StoreRoot);
    if (!rootPath.empty())
    {
        documentKey.assign(rootPath.begin(), rootPath.end());
    }

    if (!key.empty())
    {
        if (!documentKey.empty() && !isPathSeparator(documentKey.back()))
        {
            documentKey += '/';
        }

        documentKey.append(key.begin(), key.end());
    }

    return documentKey;
}
bool PresetValueStore::ensureStoreDirectory() const
{
    const std::string storePath = documentPathFor(StoreRoot, {});
    if (storePath.empty() || filesystem_.exists(storePath.c_str()))
    {
        return true;
    }

    return filesystem_.mkdir(storePath.c_str()) || filesystem_.exists(storePath.c_str());
}

bool PresetValueStore::ensureParentDirectory(std::string_view filePath) const
{
    const std::string::size_type separatorIndex = filePath.find_last_of("/\\");
    if (separatorIndex == std::string::npos)
    {
        return true;
    }

    const std::string parentDirectory(filePath.substr(0, separatorIndex));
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

} // namespace lumalink