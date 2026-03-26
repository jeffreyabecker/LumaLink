#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "platform/IFileSystem.h"

namespace PicoLED
{

struct ConfigDocument
{
    bool exists = false;
    std::vector<uint8_t> content;
};

class ConfigurationManager
{
  public:
    explicit ConfigurationManager(IFileSystem& filesystem, const char* configPath);

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] ConfigDocument readDocument(std::string_view documentKey);
    bool writeDocument(std::string_view documentKey, std::span<const uint8_t> content);
    bool removeDocument(std::string_view documentKey);
    [[nodiscard]] std::vector<std::string> listDocuments(std::string_view directoryKey) const;

  private:
    [[nodiscard]] bool ensureParentDirectory(std::string_view documentKey);
    [[nodiscard]] std::string documentPath(std::string_view documentKey) const;
    void collectDocumentKeys(IFile& directory, std::string_view relativePrefix,
                             std::vector<std::string>& documentKeys) const;

    IFileSystem& filesystem_;
    std::string configPath_;
    bool initialized_ = false;
};

} // namespace PicoLED
