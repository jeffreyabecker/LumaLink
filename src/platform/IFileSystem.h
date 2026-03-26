#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace PicoLED
{

enum class FileOpenMode
{
    Read,
    Write,
    ReadWrite,
};

class IFile
{
  public:
    virtual ~IFile() = default;

    [[nodiscard]] virtual bool valid() const = 0;
    [[nodiscard]] virtual bool isDirectory() const = 0;
    [[nodiscard]] virtual std::optional<std::size_t> size() = 0;
    [[nodiscard]] virtual std::string name() = 0;
    [[nodiscard]] virtual std::unique_ptr<IFile> openNextFile() = 0;
    virtual std::size_t read(std::span<uint8_t> buffer) = 0;
    virtual std::size_t write(std::span<const uint8_t> buffer) = 0;
    virtual void flush() = 0;
    virtual void close() = 0;
};

using FileHandle = std::unique_ptr<IFile>;

class IFileSystem
{
  public:
    virtual ~IFileSystem() = default;

    virtual bool begin() = 0;
    [[nodiscard]] virtual bool exists(std::string_view path) const = 0;
    virtual bool mkdir(std::string_view path) = 0;
    [[nodiscard]] virtual FileHandle open(std::string_view path, FileOpenMode mode) = 0;
    virtual bool remove(std::string_view path) = 0;
    virtual bool rename(std::string_view from, std::string_view to) = 0;
};

} // namespace PicoLED