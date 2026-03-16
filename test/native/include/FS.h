#pragma once

#include <filesystem>
#include <fstream>
#include <cstdint>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "Arduino.h"

class File
{
  public:
    File() = default;

    explicit File(std::filesystem::path path)
        : path_(std::move(path)), isDirectory_(std::filesystem::is_directory(path_))
    {
        if (!isDirectory_)
        {
            return;
        }

        std::error_code errorCode;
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

    explicit File(std::filesystem::path path, std::ios::openmode mode)
        : path_(std::move(path)), stream_(path_, mode | std::ios::binary)
    {
    }

    explicit operator bool() const
    {
        if (isDirectory_)
        {
            return !path_.empty() && std::filesystem::exists(path_);
        }

        return stream_.is_open();
    }

    [[nodiscard]] bool isDirectory() const { return isDirectory_; }

    [[nodiscard]] const char* name()
    {
        nameCache_ = path_.filename().generic_string();
        return nameCache_.c_str();
    }

    [[nodiscard]] File openNextFile()
    {
        if (!isDirectory_ || directoryEntryIndex_ >= directoryEntries_.size())
        {
            return File();
        }

        const std::filesystem::path entryPath = directoryEntries_[directoryEntryIndex_++];
        if (std::filesystem::is_directory(entryPath))
        {
            return File(entryPath);
        }

        return File(entryPath, std::ios::in);
    }

    [[nodiscard]] std::string readString()
    {
        std::ostringstream buffer;
        buffer << stream_.rdbuf();
        return buffer.str();
    }

    [[nodiscard]] std::size_t size()
    {
        const std::streampos currentPosition = stream_.tellg();
        stream_.seekg(0, std::ios::end);
        const std::streampos endPosition = stream_.tellg();
        stream_.seekg(currentPosition, std::ios::beg);
        return endPosition >= 0 ? static_cast<std::size_t>(endPosition) : 0;
    }

    [[nodiscard]] std::size_t readBytes(char* buffer, std::size_t length)
    {
        if (length == 0)
        {
            return 0;
        }

        stream_.read(buffer, static_cast<std::streamsize>(length));
        return static_cast<std::size_t>(stream_.gcount());
    }

    [[nodiscard]] std::size_t write(const std::string& content)
    {
        stream_.write(content.data(), static_cast<std::streamsize>(content.size()));
        return stream_ ? content.size() : 0;
    }

    [[nodiscard]] std::size_t write(const uint8_t* content, std::size_t length)
    {
        if (length == 0)
        {
            return 0;
        }

        stream_.write(reinterpret_cast<const char*>(content), static_cast<std::streamsize>(length));
        return stream_ ? length : 0;
    }

    void flush() { stream_.flush(); }

    void close()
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
    std::vector<std::filesystem::path> directoryEntries_;
    std::size_t directoryEntryIndex_ = 0;
    std::string nameCache_;
};

class FS
{
  public:
    FS() = default;

    explicit FS(std::filesystem::path rootPath) : rootPath_(std::move(rootPath)) {}

    void setRootPath(std::filesystem::path rootPath) { rootPath_ = std::move(rootPath); }

    [[nodiscard]] bool begin()
    {
        if (rootPath_.empty())
        {
            return false;
        }

        std::error_code errorCode;
        std::filesystem::create_directories(rootPath_, errorCode);
        return !errorCode;
    }

    [[nodiscard]] bool exists(const char* path) const { return std::filesystem::exists(resolve(path)); }

    [[nodiscard]] bool exists(const String& path) const { return std::filesystem::exists(resolve(path)); }

    [[nodiscard]] bool mkdir(const char* path)
    {
        std::error_code errorCode;
        std::filesystem::create_directories(resolve(path), errorCode);
        return !errorCode;
    }

    [[nodiscard]] File open(const String& path, const char* mode) { return open(resolve(path), mode); }

    [[nodiscard]] File open(const char* path, const char* mode) { return open(resolve(path), mode); }

    [[nodiscard]] bool remove(const String& path)
    {
        std::error_code errorCode;
        const bool removed = std::filesystem::remove(resolve(path), errorCode);
        return !errorCode && removed;
    }

    [[nodiscard]] bool rename(const String& from, const String& to)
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

  private:
    [[nodiscard]] File open(const std::filesystem::path& path, const char* mode)
    {
        if (std::filesystem::is_directory(path))
        {
            return File(path);
        }

        std::error_code errorCode;
        std::filesystem::create_directories(path.parent_path(), errorCode);
        if (errorCode)
        {
            return File();
        }

        std::ios::openmode openMode = std::ios::binary;
        if (mode != nullptr && std::string(mode).find('w') != std::string::npos)
        {
            openMode |= std::ios::out | std::ios::trunc;
        }
        else
        {
            openMode |= std::ios::in;
        }

        return File(path, openMode);
    }

    [[nodiscard]] std::filesystem::path resolve(const String& path) const { return resolve(path.c_str()); }

    [[nodiscard]] std::filesystem::path resolve(const char* path) const
    {
        std::string normalized = path != nullptr ? path : "";
        while (!normalized.empty() && (normalized.front() == '/' || normalized.front() == '\\'))
        {
            normalized.erase(normalized.begin());
        }

        return rootPath_ / normalized;
    }

    std::filesystem::path rootPath_;
};