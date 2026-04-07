#pragma once

#include <filesystem>
#include <string>
#include <LumaLinkPlatform.h>
#include <lumalink/platform/memory/MemoryFileAdapter.h>

#include "platform/IFileSystem.h"

namespace PicoLED::Test
{

class HostFsFixture
{
  public:
    HostFsFixture() : rootPath_("/memory"), configRoot_("/config") {}

    ~HostFsFixture() = default;

    HostFsFixture(const HostFsFixture&) = delete;
    HostFsFixture& operator=(const HostFsFixture&) = delete;

    [[nodiscard]] IFileSystem& filesystem() { return fileSystem_; }
    [[nodiscard]] const std::string& configRoot() const { return configRoot_; }

    [[nodiscard]] const std::filesystem::path& rootPath() const { return rootPath_; }

  private:
    std::filesystem::path rootPath_;
    std::string configRoot_{};
    lumalink::platform::memory::MemoryFileSystem fileSystem_{};
};

} // namespace PicoLED::Test