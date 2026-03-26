#include "platform/arduino/ArduinoFileSystemAdapter.h"

#include <memory>
#include <utility>

namespace PicoLED
{

namespace
{

class ArduinoFile final : public IFile
{
  public:
    explicit ArduinoFile(File file) : file_(std::move(file)) {}

    [[nodiscard]] bool valid() const override { return static_cast<bool>(file_); }

    [[nodiscard]] bool isDirectory() const override { return file_.isDirectory(); }

    [[nodiscard]] std::optional<std::size_t> size() override
    {
        if (!valid() || isDirectory())
        {
            return std::nullopt;
        }

        return static_cast<std::size_t>(file_.size());
    }

    [[nodiscard]] std::string name() override { return valid() ? std::string(file_.name()) : std::string(); }

    [[nodiscard]] FileHandle openNextFile() override
    {
        if (!valid() || !isDirectory())
        {
            return nullptr;
        }

        File nextEntry = file_.openNextFile();
        if (!nextEntry)
        {
            return nullptr;
        }

        return std::make_unique<ArduinoFile>(std::move(nextEntry));
    }

    std::size_t read(const std::span<uint8_t> buffer) override
    {
        if (!valid() || isDirectory() || buffer.empty())
        {
            return 0;
        }

        return file_.readBytes(reinterpret_cast<char*>(buffer.data()), buffer.size());
    }

    std::size_t write(const std::span<const uint8_t> buffer) override
    {
        if (!valid() || isDirectory() || buffer.empty())
        {
            return 0;
        }

        return file_.write(buffer.data(), buffer.size());
    }

    void flush() override
    {
        if (valid() && !isDirectory())
        {
            file_.flush();
        }
    }

    void close() override { file_.close(); }

  private:
    File file_;
};

[[nodiscard]] std::string makeOwnedPath(const std::string_view path)
{
    return std::string(path.begin(), path.end());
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

    return std::make_unique<ArduinoFile>(std::move(file));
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

} // namespace PicoLED