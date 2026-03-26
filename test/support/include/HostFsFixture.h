#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>

#include <FS.h>

#include "platform/ArduinoFileSystemAdapter.h"

namespace PicoLED::Test
{

class HostFsFixture
{
  public:
    HostFsFixture()
        : rootPath_(std::filesystem::temp_directory_path() / uniqueDirectoryName()), filesystem_(rootPath_),
          fileSystemAdapter_(filesystem_)
    {
        std::error_code errorCode;
        std::filesystem::remove_all(rootPath_, errorCode);
    }

    ~HostFsFixture()
    {
        std::error_code errorCode;
        std::filesystem::remove_all(rootPath_, errorCode);
    }

    HostFsFixture(const HostFsFixture&) = delete;
    HostFsFixture& operator=(const HostFsFixture&) = delete;

    [[nodiscard]] IFileSystem& filesystem() { return fileSystemAdapter_; }

    [[nodiscard]] const std::filesystem::path& rootPath() const { return rootPath_; }

  private:
    [[nodiscard]] static std::string uniqueDirectoryName()
    {
        static std::atomic<std::uint32_t> counter = 0;
        return "picoled-test-" + std::to_string(counter.fetch_add(1, std::memory_order_relaxed));
    }

    std::filesystem::path rootPath_;
    FS filesystem_;
    ArduinoFilesystemAdapter fileSystemAdapter_;
};

} // namespace PicoLED::Test