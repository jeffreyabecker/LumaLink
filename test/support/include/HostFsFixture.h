#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <LumaLinkPlatform.h>
#include <lumalink/platform/memory/MemoryFileAdapter.h>

namespace lumalink::test
{

class HostFsFixture
{
  public:
    HostFsFixture()
        : rootPath_("/memory"), configRoot_("/config"),
          fileSystem_(std::make_shared<lumalink::platform::memory::MemoryFileSystem>())
    {
    }

    ~HostFsFixture() = default;

    HostFsFixture(const HostFsFixture&) = delete;
    HostFsFixture& operator=(const HostFsFixture&) = delete;

    std::shared_ptr<lumalink::platform::filesystem::IFileSystem> filesystemOwner() const
    {
        return std::static_pointer_cast<lumalink::platform::filesystem::IFileSystem>(fileSystem_);
    }

    lumalink::platform::filesystem::IFileSystem& filesystem() const { return *fileSystem_; }
    const std::string& configRoot() const { return configRoot_; }

    const std::filesystem::path& rootPath() const { return rootPath_; }

  private:
    std::filesystem::path rootPath_;
    std::string configRoot_{};
    std::shared_ptr<lumalink::platform::memory::MemoryFileSystem> fileSystem_{};
};

} // namespace lumalink::test