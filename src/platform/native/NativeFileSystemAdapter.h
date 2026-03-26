#pragma once

#include <filesystem>

#include "platform/IFileSystem.h"

namespace PicoLED
{

class NativeFileSystemAdapter final : public IFileSystem
{
  public:
    explicit NativeFileSystemAdapter(std::filesystem::path rootPath);

    bool begin() override;
    [[nodiscard]] bool exists(std::string_view path) const override;
    bool mkdir(std::string_view path) override;
    [[nodiscard]] FileHandle open(std::string_view path, FileOpenMode mode) override;
    bool remove(std::string_view path) override;
    bool rename(std::string_view from, std::string_view to) override;

  private:
    [[nodiscard]] std::filesystem::path resolve(std::string_view path) const;

    std::filesystem::path rootPath_;
};

} // namespace PicoLED