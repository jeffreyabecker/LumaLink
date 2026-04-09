#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <ArduinoJson.h>
#include <LumaLinkJson.h>
#include <LumaLinkPlatform.h>

namespace lumalink
{

struct ConfigDocument
{
    bool exists = false;
    std::vector<uint8_t> content;
};

class ConfigurationManager
{
  public:
    explicit ConfigurationManager(lumalink::platform::filesystem::IFileSystem& filesystem, const char* configPath);

        [[nodiscard]] static std::string documentKeyFor(std::string_view rootPath, std::string_view key);

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] ConfigDocument readDocument(std::string_view documentKey);
    bool writeDocument(std::string_view documentKey, std::span<const uint8_t> content);
    bool removeDocument(std::string_view documentKey);
    [[nodiscard]] std::vector<std::string> listDocuments(std::string_view directoryKey) const;

  private:
    [[nodiscard]] bool ensureParentDirectory(std::string_view documentKey);
    [[nodiscard]] std::string documentPath(std::string_view documentKey) const;

    lumalink::platform::filesystem::IFileSystem& filesystem_;
    std::string configPath_;
    bool initialized_ = false;
};

class TypedConfigurationManager
{
  public:
    enum class DocumentFormat : uint8_t
    {
        Json = 0,
        MessagePack = 1,
    };

#ifndef LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT
#define LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT (0)
#endif
    static constexpr DocumentFormat PreferredDocumentFormat =
        LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT == 0 ? DocumentFormat::Json : DocumentFormat::MessagePack;

    explicit TypedConfigurationManager(ConfigurationManager& configurationManager)
        : configurationManager_(configurationManager)
    {
    }

    [[nodiscard]] ConfigurationManager& inner() { return configurationManager_; }
    [[nodiscard]] const ConfigurationManager& inner() const { return configurationManager_; }

    bool removeDocument(std::string_view documentKey)
    {
        const std::string baseKey = baseDocumentKey(documentKey);
        const std::string explicitPath(documentKey);

        bool removed = true;
        const auto removeIfNeeded = [this, &removed, &explicitPath](const std::string& path)
        {
            if (path == explicitPath)
            {
                return;
            }

            removed = configurationManager_.removeDocument(path) && removed;
        };

        if (hasKnownExtension(documentKey))
        {
            removed = configurationManager_.removeDocument(explicitPath) && removed;
        }

        removeIfNeeded(withExtension(baseKey, DocumentFormat::Json));
        removeIfNeeded(withExtension(baseKey, DocumentFormat::MessagePack));
        removeIfNeeded(withLegacyMessagePackExtension(baseKey));
        return removed;
    }

    template <typename TDocument, typename TDocumentSpec>
    [[nodiscard]] std::optional<TDocument> readDocument(std::string_view documentKey)
    {
        if (hasKnownExtension(documentKey))
        {
            return readDocumentAtPath<TDocument, TDocumentSpec>(documentKey);
        }

        const std::string baseKey = baseDocumentKey(documentKey);
        if constexpr (PreferredDocumentFormat == DocumentFormat::MessagePack)
        {
            if (const auto document =
                    readDocumentAtPath<TDocument, TDocumentSpec>(withExtension(baseKey, DocumentFormat::MessagePack)))
            {
                return document;
            }

            if (const auto document =
                    readDocumentAtPath<TDocument, TDocumentSpec>(withLegacyMessagePackExtension(baseKey)))
            {
                return document;
            }

            return readDocumentAtPath<TDocument, TDocumentSpec>(withExtension(baseKey, DocumentFormat::Json));
        }
        else
        {
            if (const auto document =
                    readDocumentAtPath<TDocument, TDocumentSpec>(withExtension(baseKey, DocumentFormat::Json)))
            {
                return document;
            }

            if (const auto document =
                    readDocumentAtPath<TDocument, TDocumentSpec>(withExtension(baseKey, DocumentFormat::MessagePack)))
            {
                return document;
            }

            return readDocumentAtPath<TDocument, TDocumentSpec>(withLegacyMessagePackExtension(baseKey));
        }
    }

    template <typename TDocument, typename TDocumentSpec>
    bool writeDocument(std::string_view documentKey, const TDocument& document)
    {
        JsonDocument jsonDocument;
        const auto encoded = lumalink::json::serialize<TDocumentSpec>(document, jsonDocument);
        if (!encoded.has_value())
        {
            return false;
        }

        const bool explicitExtension = hasKnownExtension(documentKey);
        const std::string baseKey = baseDocumentKey(documentKey);
        const DocumentFormat targetFormat =
            explicitExtension ? formatForDocumentKey(documentKey) : PreferredDocumentFormat;
        const std::string targetPath =
            explicitExtension ? std::string(documentKey) : withExtension(baseKey, targetFormat);

        const std::optional<std::vector<uint8_t>> content = serializeDocument(jsonDocument, targetFormat);
        if (!content.has_value())
        {
            return false;
        }

        if (!configurationManager_.writeDocument(targetPath,
                                                 std::span<const uint8_t>(content->data(), content->size())))
        {
            return false;
        }

        bool removed = true;
        const auto removeIfNeeded = [this, &removed, &targetPath](const std::string& path)
        {
            if (path == targetPath)
            {
                return;
            }

            removed = configurationManager_.removeDocument(path) && removed;
        };

        removeIfNeeded(withExtension(baseKey, DocumentFormat::Json));
        removeIfNeeded(withExtension(baseKey, DocumentFormat::MessagePack));
        removeIfNeeded(withLegacyMessagePackExtension(baseKey));
        return removed;
    }

  private:
    [[nodiscard]] static bool hasKnownExtension(std::string_view documentKey)
    {
        return endsWith(documentKey, JsonExtension) || endsWith(documentKey, MessagePackExtension) ||
               endsWith(documentKey, LegacyMessagePackExtension);
    }

    [[nodiscard]] static DocumentFormat formatForDocumentKey(std::string_view documentKey)
    {
        if (endsWith(documentKey, JsonExtension))
        {
            return DocumentFormat::Json;
        }

        return DocumentFormat::MessagePack;
    }

    [[nodiscard]] static std::string baseDocumentKey(std::string_view documentKey)
    {
        if (endsWith(documentKey, JsonExtension))
        {
            return std::string(documentKey.substr(0, documentKey.size() - JsonExtension.size()));
        }

        if (endsWith(documentKey, MessagePackExtension))
        {
            return std::string(documentKey.substr(0, documentKey.size() - MessagePackExtension.size()));
        }

        if (endsWith(documentKey, LegacyMessagePackExtension))
        {
            return std::string(documentKey.substr(0, documentKey.size() - LegacyMessagePackExtension.size()));
        }

        return std::string(documentKey);
    }

    [[nodiscard]] static std::string withExtension(const std::string& baseKey, const DocumentFormat format)
    {
        return baseKey + std::string(format == DocumentFormat::Json ? JsonExtension : MessagePackExtension);
    }

    [[nodiscard]] static std::string withLegacyMessagePackExtension(const std::string& baseKey)
    {
        return baseKey + std::string(LegacyMessagePackExtension);
    }

    template <typename TDocument, typename TDocumentSpec>
    [[nodiscard]] std::optional<TDocument> readDocumentAtPath(std::string_view documentPath)
    {
        const ConfigDocument configDocument = configurationManager_.readDocument(documentPath);
        if (!configDocument.exists)
        {
            return std::nullopt;
        }

        return lumalink::json::deserialize<TDocument, TDocumentSpec>(configDocument.content);
    }

    [[nodiscard]] static std::optional<std::vector<uint8_t>> serializeDocument(const JsonDocument& document,
                                                                               const DocumentFormat format)
    {
        const std::size_t contentSize =
            format == DocumentFormat::Json ? measureJson(document) : measureMsgPack(document);
        std::vector<uint8_t> content(contentSize);

        const std::size_t bytesWritten =
            content.empty()
                ? 0
                : (format == DocumentFormat::Json ? serializeJson(document, content.data(), content.size())
                                                  : serializeMsgPack(document, content.data(), content.size()));
        if (bytesWritten != content.size())
        {
            return std::nullopt;
        }

        return content;
    }

    [[nodiscard]] static bool endsWith(std::string_view value, std::string_view suffix)
    {
        return value.size() >= suffix.size() && value.substr(value.size() - suffix.size()) == suffix;
    }

    static constexpr std::string_view JsonExtension = ".json";
    static constexpr std::string_view MessagePackExtension = ".mpk";
    static constexpr std::string_view LegacyMessagePackExtension = ".msgpack";

    ConfigurationManager& configurationManager_;
};

} // namespace lumalink
