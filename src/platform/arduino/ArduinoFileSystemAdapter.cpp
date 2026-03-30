#include "platform/arduino/ArduinoFileSystemAdapter.h"

#include "PicoLedBuild.h"

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace PicoLED
{

namespace
{

class ArduinoFile final : public IFile
{
  public:
    ArduinoFile(File file, std::string path) : file_(std::move(file)), path_(std::move(path))
    {
        const std::string::size_type separatorIndex = path_.find_last_of('/');
        name_ = separatorIndex == std::string::npos ? path_ : path_.substr(separatorIndex + 1);
    }

    [[nodiscard]] HttpServerAdvanced::AvailableResult available() override
    {
#if PICOLED_PLATFORM_ARDUINO
        if (!file_ || file_.isDirectory())
        {
            return HttpServerAdvanced::ExhaustedResult();
        }

        return HttpServerAdvanced::AvailableBytes(static_cast<std::size_t>(file_.available()));
#else
        return HttpServerAdvanced::TemporarilyUnavailableResult();
#endif
    }

    [[nodiscard]] bool isDirectory() const override { return file_.isDirectory(); }

    [[nodiscard]] std::optional<std::size_t> size() const override
    {
        if (!file_ || isDirectory())
        {
            return std::nullopt;
        }

        return static_cast<std::size_t>(const_cast<File&>(file_).size());
    }

    [[nodiscard]] std::string_view name() const override { return name_; }

    [[nodiscard]] std::string_view path() const override { return path_; }

    [[nodiscard]] std::optional<uint32_t> lastWriteEpochSeconds() const override { return std::nullopt; }

    std::size_t read(const HttpServerAdvanced::span<uint8_t> buffer) override
    {
        if (!file_ || isDirectory() || buffer.empty())
        {
            return 0;
        }

        return file_.readBytes(reinterpret_cast<char*>(buffer.data()), buffer.size());
    }

    std::size_t peek(const HttpServerAdvanced::span<uint8_t> buffer) override
    {
#if PICOLED_PLATFORM_ARDUINO
        if (!file_ || isDirectory() || buffer.empty())
        {
            return 0;
        }

        const auto position = file_.position();
        const std::size_t bytesRead = file_.readBytes(reinterpret_cast<char*>(buffer.data()), buffer.size());
        (void)file_.seek(position);
        return bytesRead;
#else
        (void)buffer;
        return 0;
#endif
    }

    std::size_t write(const HttpServerAdvanced::span<const uint8_t> buffer) override
    {
        if (!file_ || isDirectory() || buffer.empty())
        {
            return 0;
        }

        return file_.write(buffer.data(), buffer.size());
    }

    void flush() override
    {
        if (file_ && !isDirectory())
        {
            file_.flush();
        }
    }

    void close() override { file_.close(); }

  private:
    File file_;
    std::string path_{};
    std::string name_{};
};

[[nodiscard]] std::string makeOwnedPath(const std::string_view path)
{
    return std::string(path.begin(), path.end());
}

[[nodiscard]] std::string normalizePath(const std::string_view path)
{
    std::string normalized(path.begin(), path.end());
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    return normalized;
}

[[nodiscard]] std::string trimTrailingSlash(std::string path)
{
    while (path.size() > 1 && !path.empty() && path.back() == '/')
    {
        path.pop_back();
    }

    return path;
}

[[nodiscard]] std::string relativeChildPath(std::string_view rootPath, std::string_view childPath)
{
    std::string normalizedRoot = trimTrailingSlash(normalizePath(rootPath));
    std::string normalizedChild = normalizePath(childPath);

    if (!normalizedRoot.empty() && normalizedChild.starts_with(normalizedRoot))
    {
        normalizedChild.erase(0, normalizedRoot.size());
        while (!normalizedChild.empty() && normalizedChild.front() == '/')
        {
            normalizedChild.erase(normalizedChild.begin());
        }
    }

    return normalizedChild;
}

struct ListResult
{
    bool success = true;
    bool continueListing = true;
};

[[nodiscard]] ListResult listDirectoryEntries(File& directory, std::string_view rootPath,
                                              const DirectoryEntryCallback& callback, const bool recursive)
{
    if (!directory || !directory.isDirectory())
    {
        return ListResult{.success = false, .continueListing = false};
    }

    for (File entry = directory.openNextFile(); entry; entry = directory.openNextFile())
    {
        const std::string relativePath = relativeChildPath(rootPath, entry.name());
        if (relativePath.empty())
        {
            continue;
        }

        const std::string::size_type separatorIndex = relativePath.find_last_of('/');
        const std::string entryName =
            separatorIndex == std::string::npos ? relativePath : relativePath.substr(separatorIndex + 1);

        const DirectoryEntry directoryEntry{
            .name = entryName,
            .path = relativePath,
            .isDirectory = entry.isDirectory(),
        };

        if (!callback(directoryEntry))
        {
            return ListResult{.success = true, .continueListing = false};
        }

        if (recursive && entry.isDirectory())
        {
            const ListResult nestedResult = listDirectoryEntries(entry, rootPath, callback, true);
            if (!nestedResult.success || !nestedResult.continueListing)
            {
                return nestedResult;
            }
        }
    }

    return ListResult{};
}

[[nodiscard]] const char* openModeString(const FileOpenMode mode)
{
    switch (mode)
    {
        case FileOpenMode::Read:
            return "r";
        case FileOpenMode::Write:
            return "w";
        case FileOpenMode::ReadWrite:
            return "r+";
    }

    return "r";
}

} // namespace

ArduinoFilesystemAdapter::ArduinoFilesystemAdapter(FS& filesystem) : filesystem_(filesystem)
{
}

bool ArduinoFilesystemAdapter::begin()
{
    return filesystem_.begin();
}

bool ArduinoFilesystemAdapter::exists(const std::string_view path) const
{
    const std::string ownedPath = makeOwnedPath(path);
    return filesystem_.exists(ownedPath.c_str());
}

bool ArduinoFilesystemAdapter::mkdir(const std::string_view path)
{
    const std::string ownedPath = makeOwnedPath(path);
    return filesystem_.mkdir(ownedPath.c_str());
}

FileHandle ArduinoFilesystemAdapter::open(const std::string_view path, const FileOpenMode mode)
{
    const std::string ownedPath = makeOwnedPath(path);
    File file = filesystem_.open(ownedPath.c_str(), openModeString(mode));
    if (!file)
    {
        return nullptr;
    }

    return std::make_unique<ArduinoFile>(std::move(file), normalizePath(ownedPath));
}

bool ArduinoFilesystemAdapter::remove(const std::string_view path)
{
    const std::string ownedPath = makeOwnedPath(path);
    return filesystem_.remove(ownedPath.c_str());
}

bool ArduinoFilesystemAdapter::rename(const std::string_view from, const std::string_view to)
{
    const std::string fromPath = makeOwnedPath(from);
    const std::string toPath = makeOwnedPath(to);
    return filesystem_.rename(fromPath.c_str(), toPath.c_str());
}

bool ArduinoFilesystemAdapter::list(const std::string_view directoryPath, const DirectoryEntryCallback& callback,
                                    const bool recursive)
{
    const std::string ownedPath = makeOwnedPath(directoryPath);
    File directory = filesystem_.open(ownedPath.c_str(), "r");
    if (!directory || !directory.isDirectory())
    {
        return false;
    }

    return listDirectoryEntries(directory, normalizePath(directoryPath), callback, recursive).success;
}

} // namespace PicoLED