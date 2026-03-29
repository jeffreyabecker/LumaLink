#pragma once

#include <atomic>
#include <compat/platform/NativeFileAdapter.h>
#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>

#include "platform/IFileSystem.h"

namespace PicoLED::Test
{

class HostFsFixture
{
  public:
    HostFsFixture()
        : rootPath_(std::filesystem::temp_directory_path() / uniqueDirectoryName()), configRoot_("/config"),
          fileSystem_(rootPath_.generic_string())
    {
        std::error_code errorCode;
        std::filesystem::remove_all(rootPath_, errorCode);
        std::filesystem::create_directories(rootPath_, errorCode);
    }

    ~HostFsFixture()
    {
        std::error_code errorCode;
        std::filesystem::remove_all(rootPath_, errorCode);
    }

    HostFsFixture(const HostFsFixture&) = delete;
    HostFsFixture& operator=(const HostFsFixture&) = delete;

    [[nodiscard]] IFileSystem& filesystem() { return fileSystem_; }
    [[nodiscard]] const std::string& configRoot() const { return configRoot_; }

    [[nodiscard]] const std::filesystem::path& rootPath() const { return rootPath_; }

  private:
    [[nodiscard]] static std::string uniqueDirectoryName()
    {
        static std::atomic<std::uint32_t> counter = 0;
        return "picoled-test-" + std::to_string(counter.fetch_add(1, std::memory_order_relaxed));
    }

    std::filesystem::path rootPath_;
    std::string configRoot_{};
    HttpServerAdvanced::Compat::platform::NativeFS fileSystem_{};
};

} // namespace PicoLED::Test