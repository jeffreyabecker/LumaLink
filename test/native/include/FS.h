#pragma once

#include <filesystem>
#include <fstream>
#include <cstdint>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>

#include "Arduino.h"

class File
{
  public:
    File() = default;

    explicit File(std::filesystem::path path, std::ios::openmode mode)
        : stream_(std::move(path), mode | std::ios::binary)
    {
    }

    explicit operator bool() const { return stream_.is_open(); }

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
    }

  private:
    std::fstream stream_;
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