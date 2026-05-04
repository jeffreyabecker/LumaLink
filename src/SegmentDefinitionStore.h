#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ConfigurationManager.h"
#include "SegmentsDefinition.h"

namespace lumalink
{

class SegmentDefinitionStore
{
  public:
    explicit SegmentDefinitionStore(ConfigurationManager& configurationManager);

    bool begin();

    [[nodiscard]] std::vector<SegmentDefinition> list() const;
    [[nodiscard]] std::optional<SegmentDefinition> findByKey(std::string_view segmentKey) const;
    [[nodiscard]] bool contains(std::string_view segmentKey) const;

    bool upsert(SegmentDefinition segmentDefinition);
    bool remove(std::string_view segmentKey);
    [[nodiscard]] std::optional<std::vector<std::string>> removeMappedToOutput(std::string_view outputKey);

  private:
    [[nodiscard]] std::string documentKey(std::string_view segmentKey) const;
    [[nodiscard]] std::vector<std::string> listedKeys() const;
    bool migrateLegacyDocument();

    ConfigurationManager& configurationManager_;
};

} // namespace lumalink