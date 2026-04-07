#pragma once

#include <optional>
#include <span>
#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <LumaLinkPlatform.h>
#include "render/PaletteDefinitions.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink
{

struct StoppedPaletteRecord
{
    std::string id;
    std::string displayName;
    std::string stops;

    [[nodiscard]] bool operator==(const StoppedPaletteRecord& other) const = default;
};

class PaletteCatalogStore
{
  public:
    PaletteCatalogStore();
    explicit PaletteCatalogStore(lumalink::platform::filesystem::IFileSystem& filesystem);
    ~PaletteCatalogStore();

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] std::vector<PaletteCatalogEntry> palettes() const;
    [[nodiscard]] const PaletteCatalogEntry* findPalette(std::string_view paletteId) const;
    [[nodiscard]] uint64_t catalogVersion() const;
    [[nodiscard]] uint64_t libraryVersion() const;
    [[nodiscard]] std::vector<StoppedPaletteRecord> stoppedPalettes() const;
    [[nodiscard]] std::optional<StoppedPaletteRecord> findStoppedPalette(std::string_view paletteId) const;
    [[nodiscard]] std::span<const std::string> homepagePaletteIds() const;
    [[nodiscard]] RuntimePaletteHandle createPalette(std::string_view source) const;
    bool registerPalette(std::string id, std::string displayName,
                         std::vector<render::EffectParameterDescriptor> parameters, RuntimePaletteFactory factory);
    bool upsertStoppedPalette(std::string id, std::string displayName, std::string stops);
    bool removeStoppedPalette(std::string_view paletteId);
    bool setHomepagePaletteIds(std::vector<std::string> paletteIds);

  private:
    [[nodiscard]] static std::optional<std::string> validateStoppedPaletteId(std::string_view id);
    [[nodiscard]] static std::optional<std::string> validateStoppedPaletteDisplayName(std::string_view displayName);
    [[nodiscard]] static std::optional<std::string> validateStoppedPaletteStops(std::string_view stops);
    [[nodiscard]] static std::string normalizePath(std::string_view path);
    [[nodiscard]] static std::string relativeListedPath(std::string_view rootPath, std::string_view entryPath);
    [[nodiscard]] static std::string documentPathFor(std::string_view rootPath, std::string_view key);
    [[nodiscard]] bool ensureDirectory(std::string_view directoryPath) const;
    [[nodiscard]] bool ensureParentDirectory(std::string_view filePath) const;
    [[nodiscard]] std::vector<std::string> listDocumentKeys(std::string_view rootPath) const;
    [[nodiscard]] std::optional<std::vector<uint8_t>> readDocument(std::string_view documentPath) const;
    [[nodiscard]] bool writeDocument(std::string_view documentPath, std::span<const uint8_t> payload) const;
    [[nodiscard]] bool removeDocument(std::string_view documentPath) const;
    [[nodiscard]] bool loadStoppedPalettes();
    [[nodiscard]] std::optional<StoppedPaletteRecord> loadStoppedPaletteRecord(std::string_view paletteId) const;
    [[nodiscard]] bool loadHomepageCuration();
    [[nodiscard]] bool writeStoppedPaletteDocument(const StoppedPaletteRecord& record) const;
    [[nodiscard]] bool writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const;
    void normalizeHomepagePaletteIds(std::vector<std::string>& paletteIds) const;
    [[nodiscard]] bool paletteIdExists(std::string_view paletteId) const;
    [[nodiscard]] bool registerPaletteInternal(std::string id, std::string displayName,
                                               std::vector<render::EffectParameterDescriptor> parameters,
                                               RuntimePaletteFactory factory);
    [[nodiscard]] RuntimePaletteHandle createRegisteredPalette(std::string_view paletteId) const;

    struct RegisteredPaletteRecord
    {
      PaletteCatalogEntry entry;
      RuntimePaletteFactory factory;
    };

    lumalink::platform::filesystem::IFileSystem* filesystem_ = nullptr;
    std::vector<RegisteredPaletteRecord> registeredPalettes_{};
    std::vector<PaletteCatalogEntry> stoppedPaletteEntries_{};
    std::vector<std::string> homepagePaletteIds_{};
    uint64_t catalogVersion_ = 0;
    uint64_t libraryVersion_ = 0;
    bool initialized_ = false;
};

} // namespace lumalink