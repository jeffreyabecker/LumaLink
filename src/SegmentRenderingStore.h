#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ConfigurationManager.h"
#include "SegmentRendering.h"

namespace lumalink
{

class SegmentRenderingStore
{
  public:
    explicit SegmentRenderingStore(ConfigurationManager& configurationManager);

  bool begin(const std::vector<SegmentDefinition>& knownDefinitions);

  [[nodiscard]] std::vector<SegmentRendering> list() const;
  [[nodiscard]] std::optional<SegmentRendering> findByKey(std::string_view segmentKey) const;
    [[nodiscard]] bool contains(std::string_view segmentKey) const;
  [[nodiscard]] std::vector<std::string> activeKeys() const;

    bool upsert(SegmentRendering segment);
    bool remove(std::string_view segmentKey);
  bool removeAll(const std::vector<std::string>& segmentKeys);

  private:
  [[nodiscard]] std::string documentKey(std::string_view segmentKey) const;
  [[nodiscard]] std::vector<std::string> listedKeys() const;
  [[nodiscard]] std::vector<SegmentRendering> normalizeSegments(
    const std::vector<SegmentRendering>& segments,
    const std::vector<SegmentDefinition>& knownDefinitions) const;
  bool save(const SegmentRendering& segment);
  bool migrateLegacyDocument(const std::vector<SegmentDefinition>& knownDefinitions);
  bool clearMissingKnownDefinitions(const std::vector<SegmentDefinition>& knownDefinitions);

    ConfigurationManager& configurationManager_;
};

} // namespace lumalink