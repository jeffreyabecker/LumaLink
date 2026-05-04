#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include "ConfigurationManager.h"
#include "OutputDefinition.h"

namespace lumalink
{

class OutputDefinitionStore
{
  public:
    explicit OutputDefinitionStore(ConfigurationManager& configurationManager);

    bool begin();

    [[nodiscard]] std::vector<OutputDefinition> list() const;
    [[nodiscard]] std::optional<OutputDefinition> findByKey(std::string_view outputKey) const;
    [[nodiscard]] bool contains(std::string_view outputKey) const;

    bool upsert(OutputDefinition outputDefinition);
    bool remove(std::string_view outputKey);

  private:
    [[nodiscard]] std::string documentKey(std::string_view outputKey) const;
    [[nodiscard]] std::vector<std::string> listedKeys() const;
    bool migrateLegacyDocument();

    ConfigurationManager& configurationManager_;
};

} // namespace lumalink