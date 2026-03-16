#pragma once

#include <FS.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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
    explicit ConfigurationManager(FS& filesystem, const char* configPath);

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] ConfigDocument readDocument(std::string_view documentKey);
    bool writeDocument(std::string_view documentKey, std::span<const uint8_t> content);
    bool removeDocument(std::string_view documentKey);

  private:
    [[nodiscard]] std::string documentPath(std::string_view documentKey) const;

    FS& filesystem_;
    std::string configPath_;
    bool initialized_ = false;
};

} // namespace PicoLED
