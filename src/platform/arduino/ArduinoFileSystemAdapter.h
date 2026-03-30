#pragma once

#include <FS.h>

#include "platform/IFileSystem.h"

namespace PicoLED
{

class ArduinoFilesystemAdapter final : public IFileSystem
{
  public:
    explicit ArduinoFilesystemAdapter(FS& filesystem);

    bool begin();
    [[nodiscard]] bool exists(std::string_view path) const override;
    bool mkdir(std::string_view path) override;
    [[nodiscard]] FileHandle open(std::string_view path, FileOpenMode mode) override;
    bool remove(std::string_view path) override;
    bool rename(std::string_view from, std::string_view to) override;
    bool list(std::string_view directoryPath, const DirectoryEntryCallback& callback, bool recursive = false) override;

  private:
    FS& filesystem_;
};

} // namespace PicoLED