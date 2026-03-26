#include "platform/native/NativeFileSystemAdapter.h"

#include <fstream>
#include <system_error>
#include <utility>
#include <vector>

namespace PicoLED
{

namespace
{

class NativeFile final : public IFile
{
  public:
    NativeFile() = default;

    explicit NativeFile(std::filesystem::path path)
        : path_(std::move(path))
    {
        std::error_code errorCode;
        isDirectory_ = std::filesystem::is_directory(path_, errorCode);
        if (errorCode || !isDirectory_)
        {
            return;
        }

        for (const auto& entry : std::filesystem::directory_iterator(path_, errorCode))
        {
            if (errorCode)
            {
                directoryEntries_.clear();
                break;
            }

            directoryEntries_.push_back(entry.path());
        }
    }

    explicit NativeFile(std::filesystem::path path, std::ios::openmode mode)
        : path_(std::move(path)), stream_(path_, mode | std::ios::binary)
    {
    }

    [[nodiscard]] bool valid() const override
    {
        if (isDirectory_)
        {
            std::error_code errorCode;
            return !path_.empty() && std::filesystem::exists(path_, errorCode) && !errorCode;
        }

        return stream_.is_open();
    }

    [[nodiscard]] bool isDirectory() const override
    {
        return isDirectory_;
    }

    [[nodiscard]] std::optional<std::size_t> size() override
    {
        if (!valid() || isDirectory())
        {
            return std::nullopt;
        }

        const std::streampos currentPosition = stream_.tellg();
        stream_.seekg(0, std::ios::end);
        const std::streampos endPosition = stream_.tellg();
        stream_.seekg(currentPosition, std::ios::beg);
        if (endPosition < 0)
        {
            return std::nullopt;
        }

        return static_cast<std::size_t>(endPosition);
    }

    [[nodiscard]] std::string name() override
    {
        nameCache_ = path_.filename().generic_string();
        return nameCache_;
    }

    [[nodiscard]] FileHandle openNextFile() override
    {
        if (!isDirectory_ || directoryEntryIndex_ >= directoryEntries_.size())
        {
            return nullptr;
        }

        const std::filesystem::path entryPath = directoryEntries_[directoryEntryIndex_++];
        std::error_code errorCode;
        if (std::filesystem::is_directory(entryPath, errorCode) && !errorCode)
        {
            return std::make_unique<NativeFile>(entryPath);
        }

        return std::make_unique<NativeFile>(entryPath, std::ios::in);
    }

    std::size_t read(const std::span<uint8_t> buffer) override
    {
        if (!valid() || isDirectory() || buffer.empty())
        {
            return 0;
        }

        stream_.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
        return static_cast<std::size_t>(stream_.gcount());
    }

    std::size_t write(const std::span<const uint8_t> buffer) override
    {
        if (!valid() || isDirectory() || buffer.empty())
        {
            return 0;
        }

        stream_.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
        return stream_ ? buffer.size() : 0;
    }

    void flush() override
    {
        if (stream_.is_open())
        {
            stream_.flush();
        }
    }

    void close() override
    {
        if (stream_.is_open())
        {
            stream_.close();
        }

        directoryEntries_.clear();
        directoryEntryIndex_ = 0;
    }

  private:
    std::filesystem::path path_;
    std::fstream stream_;
    bool isDirectory_ = false;
    std::vector<std::filesystem::path> directoryEntries_{};
    std::size_t directoryEntryIndex_ = 0;
    std::string nameCache_{};
};

[[nodiscard]] std::ios::openmode nativeOpenMode(const FileOpenMode mode)
{
    switch (mode)
    {
        case FileOpenMode::Read:
            return std::ios::in;
        case FileOpenMode::Write:
            return std::ios::out | std::ios::trunc;
        case FileOpenMode::ReadWrite:
            return std::ios::in | std::ios::out;
    }

    return std::ios::in;
}

} // namespace

NativeFileSystemAdapter::NativeFileSystemAdapter(std::filesystem::path rootPath) : rootPath_(std::move(rootPath))
{
}

bool NativeFileSystemAdapter::begin()
{
    if (rootPath_.empty())
    {
        return false;
    }

    std::error_code errorCode;
    std::filesystem::create_directories(rootPath_, errorCode);
    return !errorCode;
}

bool NativeFileSystemAdapter::exists(const std::string_view path) const
{
    std::error_code errorCode;
    return std::filesystem::exists(resolve(path), errorCode) && !errorCode;
}

bool NativeFileSystemAdapter::mkdir(const std::string_view path)
{
    std::error_code errorCode;
    std::filesystem::create_directories(resolve(path), errorCode);
    return !errorCode;
}

FileHandle NativeFileSystemAdapter::open(const std::string_view path, const FileOpenMode mode)
{
    const std::filesystem::path resolvedPath = resolve(path);
    std::error_code errorCode;
    if (std::filesystem::is_directory(resolvedPath, errorCode) && !errorCode)
    {
        return std::make_unique<NativeFile>(resolvedPath);
    }

    if (mode != FileOpenMode::Read)
    {
        std::filesystem::create_directories(resolvedPath.parent_path(), errorCode);
        if (errorCode)
        {
            return nullptr;
        }
    }
    else if (!std::filesystem::exists(resolvedPath, errorCode) || errorCode)
    {
        return nullptr;
    }

    auto file = std::make_unique<NativeFile>(resolvedPath, nativeOpenMode(mode));
    if (!file->valid() && mode == FileOpenMode::ReadWrite)
    {
        std::ofstream createFile(resolvedPath, std::ios::binary | std::ios::trunc);
        createFile.close();
        file = std::make_unique<NativeFile>(resolvedPath, nativeOpenMode(mode));
    }

    return file->valid() ? std::move(file) : nullptr;
}

bool NativeFileSystemAdapter::remove(const std::string_view path)
{
    std::error_code errorCode;
    const bool removed = std::filesystem::remove(resolve(path), errorCode);
    return !errorCode && removed;
}

bool NativeFileSystemAdapter::rename(const std::string_view from, const std::string_view to)
{
    std::error_code errorCode;
    const std::filesystem::path fromPath = resolve(from);
    const std::filesystem::path toPath = resolve(to);
    std::filesystem::create_directories(toPath.parent_path(), errorCode);
    if (errorCode)
    {
        return false;
    }

    std::filesystem::rename(fromPath, toPath, errorCode);
    return !errorCode;
}

std::filesystem::path NativeFileSystemAdapter::resolve(const std::string_view path) const
{
    std::string normalized(path.begin(), path.end());
    while (!normalized.empty() && (normalized.front() == '/' || normalized.front() == '\\'))
    {
        normalized.erase(normalized.begin());
    }

    return rootPath_ / normalized;
}

} // namespace PicoLED