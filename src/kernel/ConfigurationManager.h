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

#ifndef LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT
#define LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT (1)
#endif

struct ConfigDocument
{
    bool exists = false;
    std::vector<uint8_t> content;
};

class ConfigurationManager
{
  public:
    explicit ConfigurationManager(lumalink::platform::filesystem::IFileSystem& filesystem, const char* configPath);

    enum class DocumentFormat : uint8_t
    {
        Json = 0,
        MessagePack = 1,
    };

    static constexpr DocumentFormat PreferredDocumentFormat =
        LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT == 0 ? DocumentFormat::Json : DocumentFormat::MessagePack;

    [[nodiscard]] static std::string documentKeyFor(std::string_view rootPath, std::string_view key);
    [[nodiscard]] static std::string normalizeDocumentKey(std::string_view documentKey)
    {
        return baseDocumentKey(documentKey);
    }

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] ConfigDocument readDocument(std::string_view documentKey);
    template <typename TDocument, typename TDocumentSpec>
    [[nodiscard]] std::optional<TDocument> readDocumentModel(std::string_view documentKey)
    {
        if (hasKnownExtension(documentKey))
        {
            return readDocumentModelAtPath<TDocument, TDocumentSpec>(documentKey);
        }

        const std::string baseKey = baseDocumentKey(documentKey);
        if constexpr (PreferredDocumentFormat == DocumentFormat::MessagePack)
        {
            if (const auto document =
                    readDocumentModelAtPath<TDocument, TDocumentSpec>(baseKey, DocumentFormat::MessagePack))
            {
                return document;
            }

            if (const auto document = readDocumentModelAtPath<TDocument, TDocumentSpec>(
                    withExtension(baseKey, DocumentFormat::MessagePack)))
            {
                return document;
            }

            if (const auto document =
                    readDocumentModelAtPath<TDocument, TDocumentSpec>(withLegacyMessagePackExtension(baseKey)))
            {
                return document;
            }

            return readDocumentModelAtPath<TDocument, TDocumentSpec>(withExtension(baseKey, DocumentFormat::Json));
        }

        if (const auto document = readDocumentModelAtPath<TDocument, TDocumentSpec>(baseKey, DocumentFormat::Json))
        {
            return document;
        }

        if (const auto document =
                readDocumentModelAtPath<TDocument, TDocumentSpec>(withExtension(baseKey, DocumentFormat::Json)))
        {
            return document;
        }

        if (const auto document =
                readDocumentModelAtPath<TDocument, TDocumentSpec>(withExtension(baseKey, DocumentFormat::MessagePack)))
        {
            return document;
        }

        return readDocumentModelAtPath<TDocument, TDocumentSpec>(withLegacyMessagePackExtension(baseKey));
    }

    bool writeDocument(std::string_view documentKey, std::span<const uint8_t> content);
    template <typename TDocument, typename TDocumentSpec>
    bool writeDocumentModel(std::string_view documentKey, const TDocument& document)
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
            explicitExtension ? std::string(documentKey) : baseKey;

        const std::optional<std::vector<uint8_t>> content = serializeDocument(jsonDocument, targetFormat);
        if (!content.has_value())
        {
            return false;
        }

        if (!writeDocument(targetPath, std::span<const uint8_t>(content->data(), content->size())))
        {
            return false;
        }

        return removeAlternateDocumentFormats(baseKey, targetPath);
    }

    bool removeDocument(std::string_view documentKey);
    bool removeDocumentModel(std::string_view documentKey)
    {
        const std::string baseKey = baseDocumentKey(documentKey);
        const std::string explicitPath(documentKey);
        bool removed = removeDocument(explicitPath);

        const auto removeIfNeeded = [this, &removed, &explicitPath](const std::string& path)
        {
            if (path == explicitPath)
            {
                return;
            }

            removed = removeDocument(path) && removed;
        };
        removeIfNeeded(baseKey);
        removeIfNeeded(withExtension(baseKey, DocumentFormat::Json));
        removeIfNeeded(withExtension(baseKey, DocumentFormat::MessagePack));
        removeIfNeeded(withLegacyMessagePackExtension(baseKey));
        return removed;
    }

    [[nodiscard]] std::vector<std::string> listDocuments(std::string_view directoryKey) const;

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
    [[nodiscard]] std::optional<TDocument> readDocumentModelAtPath(std::string_view documentPath)
    {
        return readDocumentModelAtPath<TDocument, TDocumentSpec>(documentPath, formatForDocumentKey(documentPath));
    }

    template <typename TDocument, typename TDocumentSpec>
    [[nodiscard]] std::optional<TDocument> readDocumentModelAtPath(std::string_view documentPath,
                                                                   const DocumentFormat format)
    {
        const ConfigDocument configDocument = readDocument(documentPath);
        if (!configDocument.exists)
        {
            return std::nullopt;
        }

        if (format == DocumentFormat::Json)
        {
            const auto source = std::string_view(reinterpret_cast<const char*>(configDocument.content.data()),
                                                configDocument.content.size());
            const auto decoded = lumalink::json::deserialize<TDocument, TDocumentSpec>(source);
            return decoded.has_value() ? std::optional<TDocument>(std::move(decoded.value())) : std::nullopt;
        }

        JsonDocument document;
        if (deserializeMsgPack(document, configDocument.content.data(), configDocument.content.size()) !=
            DeserializationError::Ok)
        {
            return std::nullopt;
        }

        const auto decoded = lumalink::json::deserialize<TDocument, TDocumentSpec>(document);
        return decoded.has_value() ? std::optional<TDocument>(std::move(decoded.value())) : std::nullopt;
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

    bool removeAlternateDocumentFormats(const std::string& baseKey, const std::string& targetPath)
    {
        bool removed = true;
        const auto removeIfNeeded = [this, &removed, &targetPath](const std::string& path)
        {
            if (path == targetPath)
            {
                return;
            }

            removed = removeDocument(path) && removed;
        };

        removeIfNeeded(baseKey);
        removeIfNeeded(withExtension(baseKey, DocumentFormat::Json));
        removeIfNeeded(withExtension(baseKey, DocumentFormat::MessagePack));
        removeIfNeeded(withLegacyMessagePackExtension(baseKey));
        return removed;
    }

    [[nodiscard]] bool ensureParentDirectory(std::string_view documentKey);
    [[nodiscard]] std::string documentPath(std::string_view documentKey) const;

    static constexpr std::string_view JsonExtension = ".json";
    static constexpr std::string_view MessagePackExtension = ".mpk";
    static constexpr std::string_view LegacyMessagePackExtension = ".msgpack";

    lumalink::platform::filesystem::IFileSystem& filesystem_;
    std::string configPath_;
    bool initialized_ = false;
};

} // namespace lumalink
